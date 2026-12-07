// ibroker.c
// Event Broker for input events.
// mouse/kdb/timer
// Created by Fred Nora. 

// It dispatches input events into the message queues 
// of the appropriate GUI threads.
// But it also sends input in stdin when we are 
// not using the GUI.

// This is an in-kernel input event handler.
// PS2 keyboard, PS2 mouse and pit timer events goes here.
// see: wmKeyEvent, wmMouseEvent and wmTimerEvent.

/*
Overview

This file is the main event broker for input events within the Gramado kernel.
It handles input from the PS/2 keyboard, PS/2 mouse, and PIT timer.
Its responsibilities are to distribute (or "broker") these events to the correct destinations:
+ The event/message queue of the window/display server (for GUI events).
+ The stdin file/stream (for terminal and console input).
+ Some events, especially certain key combinations, are processed internally within the kernel.
*/


// This is the interface for the keyboard and mouse devices.
// The input events for these devices goes here
// and then they are send to the event queue in the 
// window server's thread.

#include <kernel.h>


// Keyboard support
//#define KEYBOARD_KEY_PRESSED  0x80
#define KEYBOARD_KEY_MASK  0x7F
//#define KEYBOARD_FULL      1
//#define KEYBOARD_EMPTY     0
//#define KEYBOARD_OBF       0x01    //Output buffer flag.

#define BREAK_MASK  0x80


// If it's allowed to reboot via CAD combination.
static int CAD_is_allowed = TRUE;

// ------------------------------
// Input targets:
// see: input.h
struct input_targets_d  InputTargets;

struct input_broker_info_d  InputBrokerInfo;

static unsigned long mouse_x = 0;
static unsigned long mouse_y = 0;

//
// ================================================
//

// Workers for the 'Compare string' function.
static void do_enter_embedded_shell(int kernel_in_debug_mode);
static void do_exit_embedded_shell(void);
static void do_launch_app_via_initprocess(int index);


// Process extended keyboard strokes.
static int 
__ProcessExtendedKeyboardKeyStroke(
    int prefix,
    int msg, 
    unsigned long vk,
    unsigned long rawbyte,
    unsigned long scancode );

// Process input
static int 
__consoleProcessKeyboardInput ( 
    int msg, 
    unsigned long long1, 
    unsigned long long2 );

// Process input
// Not in console mode
static int 
__ProcessKeyboardInput ( 
    int msg, 
    unsigned long long1, 
    unsigned long long2 );


static int
ibroker_post_message_to_ds ( 
    int msg, 
    unsigned long long1, 
    unsigned long long2 );

static int
ibroker_post_message_to_fg_thread ( 
    int msg, 
    unsigned long long1, 
    unsigned long long2 );

static int
ibroker_app_wants_event(
    int tid,
    int msg,
    unsigned long vk );



//
// ================================================
//


void ibroker_use_kernelside_mouse_drawing(int flag)
{
    if (flag == TRUE)
    {
        InputBrokerInfo.use_kernelside_mouse_drawing = TRUE;
    } else {
        InputBrokerInfo.use_kernelside_mouse_drawing = FALSE;
    }
}

// API
int ibroker_get_kernelside_mouse_drawing_status(void){
    return (int) InputBrokerInfo.use_kernelside_mouse_drawing;
}


// Post an event to the Display Server's thread
static int
ibroker_post_message_to_ds ( 
    int msg, 
    unsigned long long1, 
    unsigned long long2 )
{
    if (InputTargets.target_thread_queue != TRUE)
        return (int) -1;
    if (msg < 0)
        return (int) -1;
// Send it to the thread queue of the display server
    return (int) ipc_post_message_to_ds(msg, long1, long2);
}

// Post an event to the foreground thread
static int
ibroker_post_message_to_fg_thread ( 
    int msg, 
    unsigned long long1, 
    unsigned long long2 )
{
    struct thread_d *fg_thread;
    int rv=-1;

    if (msg < 0)
        return (int) -1;

// TARGET: GUI APP
// Also to init thread

// ---- Thread validation -----------------
    if (foreground_thread < 0)
        return (int) -1;
    if (foreground_thread >= THREAD_COUNT_MAX)
        return (int) -1;
    fg_thread = (struct thread_d *) threadList[foreground_thread];
    if ((void*) fg_thread == NULL)
        return (int) -1;
    if (fg_thread->used != TRUE)
        return (int) -1;
    if (fg_thread->magic != 1234)
        return (int) -1;
    //if (fg_thread->state == ZOMBIE)
        //return (int) -1;

// ---- Message validation -----------------
    int SendIt = TRUE;

    if (msg == MSG_KEYDOWN) 
    {
        switch (long1) {
        // The problem is: 
        // TAB can end up being delivered to both the display server and the foreground app.
        case VK_TAB:
            SendIt = FALSE;
            if (fg_thread->msgctl.input_flags & THREAD_WANTS_TAB)
                SendIt = TRUE;
            break;

        //case VK_ESCAPE:
            //SendIt = FALSE;
            //if (fg_thread->msgctl.input_flags & THREAD_WANTS_ESC)
                //SendIt = TRUE;
            //break;

        // #todo: Add more keys (F1..F12, arrows, etc.)
        };
    }

// Do not send it
    if (SendIt != TRUE)
        return (int) -1;

    fg_thread->quantum = QUANTUM_MAX;

// Send it
    rv = 
    (int) ipc_post_message_to_tid(
            (tid_t) __HARDWARE_TID, 
            (tid_t) foreground_thread,
            msg, long1, long2 );

    return (int) rv;
}

// Check if the foreground app wants this event.
// Returns TRUE if the app has requested it, FALSE otherwise.
// This function is the keypoint, where it checks 
// if the current event is desired by the thread or not.
static int
ibroker_app_wants_event(
    int tid,
    int msg,
    unsigned long vk )
{
    struct thread_d *fg_thread;

    if (msg < 0)
        return FALSE;

    // Validate foreground thread
    if (tid < 0 || tid >= THREAD_COUNT_MAX)
        return FALSE;

    fg_thread = (struct thread_d *) threadList[tid];
    if ((void*) fg_thread == NULL)
        return FALSE;
    if (fg_thread->magic != 1234)
        return FALSE;

// Only check key events for now
    if (msg == MSG_KEYDOWN) 
    {
        switch (vk) {
        case VK_TAB:
            if (fg_thread->msgctl.input_flags & THREAD_WANTS_TAB)
                return TRUE;
            return FALSE;
            break;

        // #test
        case VK_ESCAPE:
            if (fg_thread->msgctl.input_flags & THREAD_WANTS_ESC)
                return TRUE;
            return FALSE;
            break;

        // Add more keys here (F1..F12, arrows, etc.)
        }
    }

/*
    if (msg == MSG_KEYUP)
    {
    }
*/ 

    return FALSE;
}


// Send ascii to the tty associated with stdin.
int ibroker_send_ascii_to_stdin(int ascii_code) 
{
    size_t wbytes = 0;
    struct tty_d *target_tty;

    if ((void*)stdin == NULL)
        return 0;
    if (stdin->magic != 1234)
        return 0;

// The tty associated with stdin.
    target_tty = stdin->tty;

    if ((void*)target_tty == NULL)
        return 0;

    if (target_tty->magic != 1234)
        return 0;

// Send the ascii code to the tty associated with stdin.
// (ascii in this case)
    wbytes = 
        (int) tty_queue_putchar( &target_tty->raw_queue, (char) ascii_code );

    return (int) wbytes;
}

void input_enter_kernel_console(void)
{
    do_enter_embedded_shell(FALSE);
}

void input_exit_kernel_console(void)
{
    do_exit_embedded_shell();
}

// Process CAD combination
int input_process_cad_combination(unsigned long flags)
{
// If it's allowed to reboot via CAD combination.
// Calling the wrapper to have a safe reboot.

    if (CAD_is_allowed == TRUE){
        return (int) do_reboot(flags);
    }

    return (int) -1;
}

// Selecting the input targets
int input_enable_this_input_target(int this_one)
{
    switch (this_one)
    {
        case INPUT_TARGET_STDIN:
            InputTargets.target_stdin = TRUE;
            break;
        case INPUT_TARGET_THREAD_QUEUE:
            InputTargets.target_thread_queue = TRUE;
            break;
        default:
            return (int) -1;
            break;
    };

    return 0;
}

int input_disable_this_input_target(int this_one)
{
    switch (this_one)
    {
        case INPUT_TARGET_STDIN:
            InputTargets.target_stdin = FALSE;
            break;
        case INPUT_TARGET_THREAD_QUEUE:
            InputTargets.target_thread_queue = FALSE;
            break;
        default:
            return (int) -1;
            break;
    };

    return 0;
}


//
// $
// ENTER/EXIT KERNEL CONSOLE
//

static void do_enter_embedded_shell(int kernel_in_debug_mode)
{
    int console_index = fg_console;
    // InputBrokerInfo.shell_flag = FALSE;

// Set up console
    jobcontrol_switch_console(0);

// Change the session type.
// This way the console owns the display device.
    console_set_session_type(0, TTY_SESSION_TYPE_CONSOLE);

// Message
    if (kernel_in_debug_mode){
        printk("[[ KERNEL IN DEBUG MODE ]]\n");
    }
    //printk("kernel console number %d\n",console_index);
    //printk("Prompt ON: Type something\n");
    //consolePrompt();  // It will refresh the screen.

// Flag
    InputBrokerInfo.shell_flag = TRUE;
}

static void do_exit_embedded_shell(void)
{

// log
    printk("\n");
    printk("Prompt OFF: Bye\n");
    printk("\n");
    refresh_screen();

// Change the session type.
// This way the display server owns the display device.
// #todo:
// We gotta check if we have a valid display server associated
// with this console.

    console_set_session_type(0, TTY_SESSION_TYPE_GUI);

    InputBrokerInfo.shell_flag = FALSE;  // done
}

// Launch an app via init process.
// Just a small range of messages are accepted.
// range: 4001~4009
// #important: 
// Only when we have a registered display server.
// Can't do it without a valid registered display server
// The init process will launch a Cliet-side GUI application.
// #test: 
// This is a test. 
// The kernel can't know about this type of application.
static void do_launch_app_via_initprocess(int index)
{

// Kernel is the sender and init process is the receiver
    const tid_t src_tid = (tid_t) __HARDWARE_TID;
    const tid_t dst_tid = (tid_t) INIT_TID;

// This is an index that selects what app the 
// init process needs to launch.
    unsigned long AppIndex = (index & 0xFFFFFFFF);

// Invalid app index
    if (AppIndex < 4001 || AppIndex > 4009)
    {
        return;
    }

// Can't do it without a valid registered display server
// It's because the app is a client-side GUI application
    if (DisplayServerInfo.initialized != TRUE){
        return;
    }

// Force unblocking
    // do_thread_ready(dst_tid);

// Sending a MSG_COMMAND message to the init process
// IN: sender tid, receiver tid, msg, index(4001~4009), 0
    ipc_post_message_to_tid(
        (tid_t) src_tid, 
        (tid_t) dst_tid,
        (int) MSG_COMMAND, 
        (unsigned long) AppIndex, 
        0 );
}


// #test
static void console_test_escape_sequences(void);
static void console_test_escape_sequences(void)
{
    int n = fg_console;

    printk("=== Escape Sequence Test ===\n\n");

    // 1. Basic colors
    console_write_string(n, "\033[31mRed text\033[0m\n");
    console_write_string(n, "\033[32mGreen text\033[0m\n");
    console_write_string(n, "\033[33mYellow text\033[0m\n");
    console_write_string(n, "\033[34mBlue text\033[0m\n");
    console_write_string(n, "\033[35mMagenta\033[0m | \033[36mCyan\033[0m | \033[37mWhite\033[0m\n");

    // 2. Bold + colors
    console_write_string(n, "\033[1;31mBold Red\033[0m | \033[1;32mBold Green\033[0m\n");

    // 3. Cursor positioning
    console_write_string(n, "\033[10;10H");           // Move to row 10, col 10 (1-based)
    console_write_string(n, "Cursor moved here!");

    // 4. Cursor movements
    console_write_string(n, "\n\nCursor moves:\n");
    console_write_string(n, "Right: \033[5C>>>>>\n");
    console_write_string(n, "Left:  \033[10D<<<<<\n");
    console_write_string(n, "Down:  \033[3Bvvv\n");
    console_write_string(n, "Up:    \033[2A^^^\n");

    // 5. Erase commands
    console_write_string(n, "\nErase tests:\n");
    console_write_string(n, "This line will be partially erased: \033[K<-- erased to end\n");
    console_write_string(n, "\033[2KFull line erased above\n");

    // 6. Save / Restore cursor
    console_write_string(n, "\033[s");                    // Save position
    console_write_string(n, "\033[20;5H");
    console_write_string(n, "Saved position text");
    console_write_string(n, "\033[u");                    // Restore
    console_write_string(n, " <-- back to saved position\n");

    // 7. Clear screen test
    //console_write_string(n, "\033[2J\033[H");           // Clear screen + home (uncomment if you want)

    console_write_string(n, "\n=== End of Escape Test ===\n");
}





// Main routine for the embedded shell.
// It compares two strings and process the service.
// The command line is in prompt[] buffer.
int ksys_shell_parse_cmdline(char *cmdline_address, size_t buffer_size)
{

// #todo
// We can check some conditions, just like if the 
// shell was already initialized.
// We can also have another shells inside the kernel,
// maybe in a loadable module. mod0.

    if (InputBrokerInfo.shell_flag != TRUE)
        goto fail;

// prompt[] buffer is where the command line is

    shellParseCommandLine(prompt, sizeof(prompt));

// Show any printing message from the functions above.
    //invalidate_screen();
    refresh_screen();
    return 0;

fail: 
    return (int) -1;
}

// Process key strokes for extended keyboard
static int 
__ProcessExtendedKeyboardKeyStroke(
    int prefix,
    int msg, 
    unsigned long vk,
    unsigned long rawbyte,
    unsigned long scancode )
{
    unsigned long ScanCode = (unsigned long) scancode;

    // #debug
    // printk("vk={%x} rc={%x} sc={%x}\n", vk, rawbyte, scancode);

    //printk("Extended key: prefix=%x msg=%d vk=%x raw=%x sc=%x\n",
       //prefix, msg, vk, rawbyte, scancode);

    // unsigned long
    if (rawbyte >= 0xFF){
        goto fail;
    }

// Pause/break support
    if (vk == VK_PAUSEBREAK)
    {
        if (msg == MSG_SYSKEYDOWN)
            printk("VK_PAUSEBREAK down\n");
        if (msg == MSG_SYSKEYUP)
            printk("VK_PAUSEBREAK up\n");
    }

// ================================================================
// ########  The app receiving all the keys is editor.bin #########
// ================================================================

    switch (msg)
    {
        case MSG_SYSKEYDOWN:
        //printk("broker: MSG_SYSKEYDOWN sc=%d\n",ScanCode);

            // Right ENTER
            if (vk == VK_RETURN)
            {
                if (ctrl_status == TRUE){
                    return 0;
                } else {
                    ibroker_post_message_to_fg_thread( MSG_KEYDOWN, VK_RETURN, ScanCode );
                    return 0;
                }
            }

            if (vk == VK_ARROW_RIGHT)
            {
                if (ctrl_status == TRUE){
                    ibroker_post_message_to_ds( MSG_CONTROL_ARROW_RIGHT, VK_ARROW_RIGHT, ScanCode );
                    return 0;
                } else {
                    ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_ARROW_RIGHT, ScanCode );
                    return 0;
                }
            }

            if (vk == VK_ARROW_UP)
            {
                if (ctrl_status == TRUE){
                    ibroker_post_message_to_ds( MSG_CONTROL_ARROW_UP, VK_ARROW_UP, ScanCode );
                    return 0;
                } else {
                    ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_ARROW_UP, ScanCode );
                    return 0;
                }
            }

            if (vk == VK_ARROW_DOWN)
            {
                if (ctrl_status == TRUE){
                    ibroker_post_message_to_ds( MSG_CONTROL_ARROW_DOWN, VK_ARROW_DOWN, ScanCode );
                    return 0;
                } else {
                    ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_ARROW_DOWN, ScanCode );                    
                    return 0;
                }
            }

            if (vk == VK_ARROW_LEFT)
            {
                if (ctrl_status == TRUE){
                    ibroker_post_message_to_ds( MSG_CONTROL_ARROW_LEFT, VK_ARROW_LEFT, ScanCode );
                    return 0;
                } else {
                    ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_ARROW_LEFT, ScanCode );
                    return 0;
                }
            }

            // Insert - E0 52	E0 D2	0x52
            if (vk == VK_INSERT)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_INSERT, ScanCode );
                return 0;
            }

            // Delete - E0 53	E0 D3	0x53
            if (vk == VK_DELETE)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_DELETE, ScanCode );
                return 0;
            }
            // Home - E0 47  E0 C7  0x47
            if (vk == VK_HOME) 
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_HOME, ScanCode );
                return 0;
            }
            // End - E0 4F	E0 CF	0x4F
            if (vk == VK_END)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_END, ScanCode );
                return 0;
            }
            // Page Up - E0 49	E0 C9	0x49
            if (vk == VK_PAGEUP)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_PAGEUP, ScanCode );
                return 0;
            }
            // Page Down - E0 51	E0 D1	0x51
            if (vk == VK_PAGEDOWN)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_PAGEDOWN, ScanCode );
                return 0;
            }
            // right ctrl  = make: E0 1D,    break: E0 F0 1D
            if (vk == VK_RCONTROL)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_RCONTROL, ScanCode );
                return 0;
            }
            // Right Alt / AltGr	E0 38	E0 B8	0x38
            if (vk == VK_ALTGR)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_ALTGR, ScanCode );
                return 0;
            }
            // SysMenu / App key	E0 5D	E0 DD	0x5D
            if (vk == VK_APPS)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYDOWN, VK_APPS, ScanCode );
                return 0;
            }

            break;

        case MSG_SYSKEYUP:
        //printk("broker: MSG_SYSKEYUP sc=%d\n",ScanCode);

            // Right ENTER
            if (vk == VK_RETURN)
            {
                if (ctrl_status == TRUE){
                    return 0;
                } else {
                    ibroker_post_message_to_fg_thread( MSG_KEYUP, VK_RETURN, ScanCode );
                    return 0;
                }
            }

            if (vk == VK_ARROW_RIGHT)
            {
                if (ctrl_status == TRUE){
                    return 0;
                } else {
                    ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_ARROW_RIGHT, ScanCode );
                    return 0;
                }
            }

            if (vk == VK_ARROW_UP)
            {
                if (ctrl_status == TRUE){
                    return 0;
                } else {
                    ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_ARROW_UP, ScanCode );
                    return 0;
                }
            }

            if (vk == VK_ARROW_DOWN)
            {
                if (ctrl_status == TRUE){
                    return 0;
                } else {
                    ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_ARROW_DOWN, ScanCode );                    
                    return 0;
                }
            }

            if (vk == VK_ARROW_LEFT)
            {
                if (ctrl_status == TRUE){
                    return 0;
                } else {
                    ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_ARROW_LEFT, ScanCode );
                    return 0;
                }
            }

            // Insert - E0 52	E0 D2	0x52
            if (vk == VK_INSERT)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_INSERT, ScanCode );
                return 0;
            }
            // Delete - E0 53	E0 D3	0x53
            if (vk == VK_DELETE)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_DELETE, ScanCode );
                return 0;
            }
            // Home - E0 47  E0 C7  0x47
            if (vk == VK_HOME)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_HOME, ScanCode );
                return 0;
            }
            // End - E0 4F	E0 CF	0x4F
            if (vk == VK_END)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_END, ScanCode );
                return 0;
            }
            // Page Up - E0 49	E0 C9	0x49
            if (vk == VK_PAGEUP)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_PAGEUP, ScanCode );
                return 0;
            }
            // Page Down - E0 51	E0 D1	0x51
            if (vk == VK_PAGEDOWN)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_PAGEDOWN, ScanCode );
                return 0;
            }

            // right ctrl  = make: E0 1D,    break: E0 F0 1D
            if (vk == VK_RCONTROL)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_RCONTROL, ScanCode );
                return 0;
            }
            // Right Alt / AltGr	E0 38	E0 B8	0x38
            if (vk == VK_ALTGR)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_ALTGR, ScanCode );
                return 0;
            }

            // SysMenu / App key	E0 5D	E0 DD	0x5D
            if (vk == VK_APPS)
            {
                ibroker_post_message_to_fg_thread( MSG_SYSKEYUP, VK_APPS, ScanCode );
                return 0;
            }
            break;

        default:
            break;
    };
    return 0;

fail:
    return (int) -1;
}

// -------------------------------
// __consoleProcessKeyboardInput:
// #bugbug: We don't wanna call the window server. Not now.
// #important:
// Isso garante que o usuário sempre podera alterar o foco
// entre as janelas do kgws usando o teclado, pois essa rotina
// é independente da thread que está em foreground.
// #todo
// Talvez a gente possa usar algo semelhando quando o window
// server estiver ativo. Mas possivelmente precisaremos 
// usar outra rotina e não essa. Pois lidaremos com uma estrutura
// de janela diferente, que esta localizada em ring3.
// From Windows:
// Because the mouse, like the keyboard, 
// must be shared among all the different threads, the OS 
// must not allow a single thread to monopolize the mouse cursor 
// by altering its shape or confining it to a small area of the screen.
// #todo
// This functions is the moment to check the current input model,
// and take a decision. It will help us to compose the event message.
// It is because each environment uses its own event format.

static int 
__consoleProcessKeyboardInput ( 
    int msg, 
    unsigned long long1, 
    unsigned long long2 )
{
// Called by wmKeyEvent().

    int Status = -1;
    char ch_buffer[2];  // char string.
    char buffer[128];   // string buffer
    unsigned long tmp_value=0;


// Not here
    if (InputBrokerInfo.shell_flag != TRUE)
        return -1;

    //debug_print("wmProcedure:\n");
    ksprintf (buffer,"My \x1b[8C string!\n"); 

// ===================================
// Control:
//     'Control + ?' belongs to the kernel.

// ===================================
// Shift:
//     'Shift + ?' belongs to the window server.

    // Who is the current virtual console?
    struct tty_d *target_tty;

//
// tty
//

    if (fg_console < 0 || fg_console > 3)
        panic("__consoleProcessKeyboardInput: fg_console");
    target_tty = (struct tty_d *) &CONSOLE_TTYS[fg_console];
    if (target_tty->magic != 1234)
        panic("__consoleProcessKeyboardInput: target_tty->magic");

//
// Dispatcher
//

    if (msg < 0){
        debug_print("__consoleProcessKeyboardInput: msg\n");
        return (int) -1;
    }

    switch (msg){

// No mouse message here. Only keyboard.
    case MSG_MOUSEMOVE:
    case MSG_MOUSEPRESSED:
    case MSG_MOUSERELEASED:
        return (int) -1;
        break;

// ==============
// msg: Keyup

    // Nothing for now
    //case MSG_KEYUP:
        //return (int) -1;
        //break;

// ==============
// msg: Keydown
    case MSG_KEYDOWN:

        // Para todas as teclas quando o console não está ativo.
        // Serão exibidas pelo window server 
        // na janela com foco de entrada,
        // Se ela for do tipo editbox.
        // O ws mandará mensagens para a thread associa
        // à janela com foco de entrada.

        // Nao proccessaremos keydown 
        // se nao estivermos em modo shell.
        if (InputBrokerInfo.shell_flag != TRUE){
            //return 0;
        }

        switch (long1){

        case VK_RETURN:
        //case '\n':
        //case '\r':
            //if (InputBrokerInfo.shell_flag != TRUE){
                //wmSendInputToWindowManager(0,MSG_KEYDOWN,long1,long2);
                //return 0;
            //}

            // Let's run the embedded shell in order to compare the strings
            if (InputBrokerInfo.shell_flag == TRUE)
            {
                kinput('\0');  // Finalize the prompt[]
                // Parse the string in prompt[].
                ksys_shell_parse_cmdline(prompt,sizeof(prompt));
                return 0;
            }
            break;

         //case 'd':
         //case 'D':
         //    if (ctrl_status==TRUE && alt_status==TRUE)
         //    {
         //        do_enter_embedded_shell(FALSE);
         //        return 0;
         //    }
         //    break;

        //case VK_TAB: 
            //printk("TAB\n"); 
            //break;

        default:

            // Console: Yes, we're using the embedded kernel console.
            // + Put the char into the prompt[] buffer.
            // + Print the char into the screen using fg_console.
            // see: chardev/console/console.c
            if (InputBrokerInfo.shell_flag == TRUE){
                consoleInputChar(long1);
                console_putchar((int) long1, fg_console);
                return 0;
            }

            // Not console
            // NO, we're not using the kernel console.
            // Pois não queremos que algum aplicativo imprima na tela
            // enquanto o console virtual está imprimindo.
            if (InputBrokerInfo.shell_flag != TRUE)
            {

                // Algumas combinações são enviadas para o display server.
                // nesse caso precisamos mudar o message code.
                // -----
                // Caso nenhuma combinação nos interesse,
                // então enviaremos teclas de digitação, inclusive 
                // com shift acionado.
                // >> Não devemos fazer isso caso algum terminal virtual
                //    esteja em foreground. Pois nesse caso, enviar 
                //    as teclas de digitação para stdin ja é o suficiente.
                // #todo: Podemos criar uma flag que diga se a thread 
                // é um terminal virtual ou não.

                // ^a = Start OF Header = 1
                if (ctrl_status == TRUE && long1 == ASCII_SOH)
                {
                    ibroker_post_message_to_fg_thread(
                        MSG_SELECT_ALL, long1, long2);
                    return 0;
                }

                // ^c = End Of Text = 3
                if (ctrl_status == TRUE && long1 == ASCII_ETX)
                {
                    ibroker_post_message_to_fg_thread(
                        MSG_COPY, long1, long2);
                    return 0;
                }

                // ^f = Acknowledgement = 6
                if (ctrl_status == TRUE && long1 == ASCII_ACK)
                {
                    ibroker_post_message_to_fg_thread(
                        MSG_FIND, long1, long2);
                    return 0;
                }

                // ^w = End Of Transition Block = 17
                // Let's close the active window with [control + w]. 
                if (ctrl_status == TRUE && long1 == ASCII_ETB)
                {
                    ibroker_post_message_to_fg_thread(
                        MSG_CLOSE, long1, long2);
                    return 0;
                }

                // ^q = Device Control 1 = 0x11
                if (ctrl_status == TRUE && long1 == ASCII_DC1)
                {
                    ibroker_post_message_to_fg_thread(
                        MSG_DC1, long1, long2);                    
                    return 0;
                }
                // ^r = Device Control 2 = 0x12
                if (ctrl_status == TRUE && long1 == ASCII_DC2)
                {
                    ibroker_post_message_to_fg_thread(
                        MSG_DC2, long1, long2);
                    return 0;
                }
                // ^s = Device Control 3 = 0x13
                // Some apps can use it as SAVE.
                if (ctrl_status == TRUE && long1 == ASCII_DC3)
                {
                    ibroker_post_message_to_fg_thread(
                        MSG_DC3, long1, long2);
                    return 0;
                }
                // ^t = Device Control 4 = 0x14
                if (ctrl_status == TRUE && long1 == ASCII_DC4)
                {
                    ibroker_post_message_to_fg_thread(
                        MSG_DC4, long1, long2);
                    return 0;
                }

                // ^v = Synchronous Idle = 22
                if (ctrl_status == TRUE && long1 == ASCII_SYN)
                {
                    ibroker_post_message_to_fg_thread(
                        MSG_PASTE, long1, long2);
                    return 0;
                }

                // ^x = Cancel = 24
                if (ctrl_status == TRUE && long1 == ASCII_CAN)
                {
                    ibroker_post_message_to_fg_thread(
                        MSG_CUT, long1, long2);
                    return 0;
                }

                // ^z = Substitute - 26
                if (ctrl_status == TRUE && long1 == ASCII_SUB)
                {
                    ibroker_post_message_to_fg_thread(
                        MSG_UNDO, long1, long2);
                    return 0;
                }

                // ...

                // [Teclas de digitação] 
                // (Inclusive com SHIFT)
                // Enviando teclas de digitação para o display server.
                // que está imprimindo na janela do tipo editbox 
                // com foco de entrada.
                // Mas ao mesmo tempo, a função wmRawkeyEvent pode ja ter
                // mandado teclas de digitação para stdin antes de chamar
                // essa rotina.

                // ?? #bugbug
                // No caso da combinação não ter sido tratada na rotina acima.
                // Enviamos combinação de [shift + tecla] de digitaçao.
                // Teclas de digitaçao sao processadas no tratador de keystrokes.

                // #test
                // NOT SENDING typing chars to the server for now.
                // Actually other routine bellow is also sanding it.
                // ibroker_post_message_to_ds( msg, long1, long2 );

                return 0;
            }
            return 0;
            break;
        };
        break;

// ==============
// msg: Syskeyup
// liberadas: teclas de funçao
// syskeyup foi enviado antes pela função que chamou essa função.
// não existe combinação de tecla de controle e syskeyup.
    case MSG_SYSKEYUP:
        // Se nenhum modificador esta acionado,
        // entao apenas enviamos a tecla de funçao 
        // para o window server.
        // Send it to the window server.
        if( shift_status != TRUE &&
            ctrl_status != TRUE &&
            alt_status != TRUE )
        {
            return 0;
        }
        break;

// ==============
// msg: Syskeydown
// Pressionadas: teclas de funçao
// Se nenhum modificador esta acionado,
// entao apenas enviamos a tecla de funçao 
// para o window server.
// Send it to the window server.
// #bugbug:
// Esse tratamento é feito pela rotina que chamou
// essa rotina. Mas isso também pode ficar aqui.
        
    case MSG_SYSKEYDOWN:

        // #??
        // Não enviamos mensagem caso não seja combinação?
        if ( shift_status != TRUE && 
             ctrl_status != TRUE && 
             alt_status != TRUE )
        {
            return 0;
        }

        // Process a set of combinations.
        switch (long1){

            // Exibir a surface do console.
            case VK_F1:
                if (ctrl_status == TRUE){
                    // control + shift + F1
                    // Full ps2 initialization and launch the app.
                    // #danger: Mouse is not well implemented yet.
                    if( shift_status == TRUE){
                        //PS2_initialization();
                        //do_launch_app_via_initprocess(4001);
                        return 0;
                    }
                    do_launch_app_via_initprocess(4001);  //terminal
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77101, 0, 0 );
                }
                if (shift_status == TRUE){
                    jobcontrol_switch_console(0);
                    //ibroker_post_message_to_ds( (int) 88101, 0, 0 );
                }
                return 0;
                break;

            case VK_F2:
                if (ctrl_status == TRUE){
                    do_launch_app_via_initprocess(4002);  //editor
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77102, 0, 0 );
                }
                if (shift_status == TRUE){
                    jobcontrol_switch_console(1);
                    //ibroker_post_message_to_ds( (int) 88102, 0, 0 );
                }
                return 0;
                break;

            case VK_F3:
                if (ctrl_status == TRUE){
                    do_launch_app_via_initprocess(4003);  //doc
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77103, 0, 0 );
                }
                if (shift_status == TRUE){
                    jobcontrol_switch_console(2);
                    //ibroker_post_message_to_ds( (int) 88103, 0, 0 );
                }
                return 0;
                break;

            case VK_F4:
                if (ctrl_status == TRUE){
                    do_launch_app_via_initprocess(4004);  //#pubterm
                    return 0;
                }
                // alt+f4: The vm handle this combination.
                // We can't use it on vms.
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77104, 0, 0 );
                    return 0;
                }
                if (shift_status == TRUE){
                    jobcontrol_switch_console(3);
                    //ibroker_post_message_to_ds( (int) 88104, 0, 0 );
                }
                return 0;
                break;

            // Reboot
            case VK_F5:
                if (ctrl_status == TRUE){
                    //do_launch_app_via_initprocess(4005);
                    //ibroker_post_message_to_ds( 33888, 0, 0 ); //#TEST
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77105, 0, 0 );
                }
                if (shift_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 88105, 0, 0 );
                    //ipc_post_message_to_foreground_thread(
                    //   ??, 1234, 1234 );
                }
                return 0;
                break;

            // Send a message to the Init process.
            // 9216 - Launch the redpill application
            case VK_F6:
                if (ctrl_status == TRUE){
                    // do_launch_app_via_initprocess(4006);
                    return 0; 
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77106, 0, 0 );
                }
                if (shift_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 88106, 0, 0 );
                }
                return 0;
                break;

            // Test 1.
            case VK_F7:
                if (ctrl_status == TRUE){
                    //do_launch_app_via_initprocess(4007);
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77107, 0, 0 );
                }
                if (shift_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 88107, 0, 0 );
                }
                return 0;
                break;

            // Test 2.
            case VK_F8:
                if (ctrl_status == TRUE){
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77108, 0, 0 );
                }
                if (shift_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 88108, 0, 0 );
                    // MSG_HOTKEY=88 | 1 = Hotkey id 1.
                    ibroker_post_message_to_ds( (int) MSG_HOTKEY, 1, 0 );
                }
                return 0;
                break;

            case VK_F9:
                // Enter ring0 embedded shell
                if (ctrl_status == TRUE){
                    do_enter_embedded_shell(FALSE);
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77109, 0, 0 );
                }
                // [Shift+F9] - Reboot
                if (shift_status == TRUE){
                    do_reboot(0);
                }
                return 0;
                break;

            case VK_F10:
                // Exit ring0 embedded shell.
                if (ctrl_status == TRUE){
                    do_exit_embedded_shell();
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77110, 0, 0 );
                }
                if (shift_status == TRUE)
                {
                    bg_initialize(COLOR_KERNEL_BACKGROUND,TRUE);
                    show_slots();   //See: tlib.c
                    //pages_calc_mem();
                    //ibroker_post_message_to_ds( (int) 88110, 0, 0 );
                }
                return 0;
                break;

            case VK_F11:
                // Mostra informaçoes sobre as threads.
                if (ctrl_status == TRUE){
                    show_slots();
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77111, 0, 0 );
                }
                // [Shift+F11] - Safe reboot
                if (shift_status == TRUE){
                   do_reboot(0);
                }
                return 0;
                break;

            case VK_F12:
                // Mostra informaçoes sobre os processos.
                if (ctrl_status == TRUE){
                    show_process_information();
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77112, 0, 0 );
                }

                // [SHIFT + F12]
                // Update all windows and show the mouse pointer.
                // IN: window, msg code, data1, data2.
                // 88112 is invalid ... we need to send a n less than 100.
                if (shift_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 88112, 0, 0 );
                    ibroker_post_message_to_ds( (int) 75, 0, 0 );
                }
                return 0;
                break;

            default:
                // nothing
                return 0;
            }

// ==============
    default:
        return (int) -1;
        break;
    };

//unexpected_fail:
    return (int) -1;

fail:
    debug_print("__consoleProcessKeyboardInput: fail\n");
    return (int) -1;
}

// Process input
unsigned long 
ksys_console_process_keyboard_input ( 
    int msg, 
    unsigned long long1, 
    unsigned long long2 )
{
    unsigned long long_rv = 0;
    int int_rv=0;

    if (msg<0)
        goto fail;

    int_rv = (int) __consoleProcessKeyboardInput(msg,long1,long2);
    long_rv = (unsigned long) (int_rv & 0xFFFFFFFF);
    return long_rv;

fail:
    return (unsigned long) long_rv;
}

// Check if a scancode maps to an extended VK.
// Uses keymap_extended[] to resolve scancode -> VK.
// Returns TRUE if the VK is one of the extended keys.
int is_extended_key(unsigned char scancode)
{
    if (keymap_extended == NULL)
        return FALSE;

    // Resolve scancode into VK using extended keymap
    unsigned char vk = keymap_extended[scancode];

    switch (vk)
    {
        case VK_INSERT:
        case VK_DELETE:
        case VK_HOME:
        case VK_END:
        case VK_PAGEUP:
        case VK_PAGEDOWN:
        case VK_ARROW_UP:
        case VK_ARROW_DOWN:
        case VK_ARROW_LEFT:
        case VK_ARROW_RIGHT:
        case VK_RCONTROL:
        case VK_ALTGR:
        case VK_APPS:
        //case VK_PAUSEBREAK:  // handled specially, but still extended
            return TRUE;
            break;
    }

    return FALSE;
}

/*
 * __ProcessKeyboardInput()
 *
 * Structured keyboard input worker.
 *
 * Unlike wmRawKeyEvent(), which deals with raw scancodes and bytes,
 * this routine handles higher-level, structured messages composed of
 * three elements (msg, long1, long2). These messages represent
 * decoded keyboard events already mapped to virtual keys.
 *
 * Responsibilities:
 * - Deliver structured key events to the display server or foreground thread.
 * - Apply filtering rules (e.g., only send Tab/Esc if the app requested them).
 * - Recognize and act on certain hotkeys/shortcuts (Ctrl+Alt+Del, function keys).
 * - Handle system-level combinations internally when required.
 *
 * In short: this is the broker stage where decoded keyboard events
 * are interpreted as shortcuts/hotkeys and routed to the correct
 * destination or consumed by the kernel.
 */

// Not in console mode
static int 
__ProcessKeyboardInput ( 
    int msg, 
    unsigned long long1, 
    unsigned long long2 )
{
// Called by wmKeyEvent().

    int Status = -1;
    char ch_buffer[2];  // char string.
    char buffer[128];   // string buffer
    unsigned long tmp_value=0;

// Not here
    if (InputBrokerInfo.shell_flag == TRUE)
        return -1;

    //debug_print("wmProcedure:\n");
    ksprintf (buffer,"My \x1b[8C string!\n"); 

// ===================================
// Control:
//     'Control + ?' belongs to the kernel.

// ===================================
// Shift:
//     'Shift + ?' belongs to the window server.

    // Who is the current virtual console?
    struct tty_d *target_tty;


//
// tty
//

    if (fg_console < 0 || fg_console > 3)
        panic("__ProcessKeyboardInput: fg_console");
    target_tty = (struct tty_d *) &CONSOLE_TTYS[fg_console];
    if (target_tty->magic != 1234)
        panic("__ProcessKeyboardInput: target_tty->magic");

//
// Dispatcher
//

    if (msg < 0){
        debug_print("__ProcessKeyboardInput: msg\n");
        return (int) -1;
    }

    switch (msg){

// No mouse message here. Only keyboard.
    case MSG_MOUSEMOVE:
    case MSG_MOUSEPRESSED:
    case MSG_MOUSERELEASED:
        return (int) -1;
        break;

// ==============
// msg: Keyup

    // Nothing for now
    //case MSG_KEYUP:
        //return (int) -1;
        //break;

// ==============
// msg: Keydown
    case MSG_KEYDOWN:

        switch (long1){

        //case VK_RETURN:
        case '\n':
        case '\r':
            break;

         //case 'd':
         //case 'D':
         //    if (ctrl_status==TRUE && alt_status==TRUE)
         //    {
         //        do_enter_embedded_shell(FALSE);
         //        return 0;
         //    }
         //    break;

        //case VK_TAB: 
            //printk("TAB\n"); 
            //break;

        default:

            // Algumas combinações são enviadas para o display server.
                // nesse caso precisamos mudar o message code.
                // -----
                // Caso nenhuma combinação nos interesse,
                // então enviaremos teclas de digitação, inclusive 
                // com shift acionado.
                // >> Não devemos fazer isso caso algum terminal virtual
                //    esteja em foreground. Pois nesse caso, enviar 
                //    as teclas de digitação para stdin ja é o suficiente.
                // #todo: Podemos criar uma flag que diga se a thread 
                // é um terminal virtual ou não.


            // ^@ [Control + Space]
            if (ctrl_status == TRUE && long1 == ASCII_NUL)
            {
                printk("Control + Space intercepted!\n");

                // Option 1: Treat it as a hotkey
                //ibroker_post_message_to_fg_thread(
                    //MSG_??, long1, long2);

                // Option 2: Forward it as ASCII_NUL to stdin
                ibroker_send_ascii_to_stdin(ASCII_NUL);

                return 0; // handled internally
            }

            // ^a = Start OF Header = 1
            if (ctrl_status == TRUE && long1 == ASCII_SOH)
            {
                //ibroker_post_message_to_ds( MSG_SELECT_ALL, long1, long2 );
                ibroker_post_message_to_fg_thread(
                    MSG_SELECT_ALL, long1, long2);
                return 0;
            }

            // ^c = End Of Text = 3
            if (ctrl_status == TRUE && long1 == ASCII_ETX)
            {
                //ibroker_post_message_to_ds( MSG_COPY, long1, long2 );
                ibroker_post_message_to_fg_thread(
                    MSG_COPY, long1, long2);
                return 0;
            }

            // ^f = Acknowledgement = 6
            if (ctrl_status == TRUE && long1 == ASCII_ACK)
            {
                //ibroker_post_message_to_ds( MSG_FIND, long1, long2 );
                ibroker_post_message_to_fg_thread(
                    MSG_FIND, long1, long2);

                return 0;
            }

            // ^w = End Of Transition Block = 17
            // Let's close the active window with [control + w]. 
            if (ctrl_status == TRUE && long1 == ASCII_ETB)
            {
                //ibroker_post_message_to_ds( MSG_CLOSE, long1, long2 );
                ibroker_post_message_to_fg_thread(
                    MSG_CLOSE, long1, long2);
                return 0;
            }

            // ^q = Device Control 1 = 0x11
            if (ctrl_status == TRUE && long1 == ASCII_DC1)
            {
                //ibroker_post_message_to_ds( MSG_DC1, long1, long2 );
                ibroker_post_message_to_fg_thread(
                    MSG_DC1, long1, long2);

                return 0;
            }
            // ^r = Device Control 2 = 0x12
            if (ctrl_status == TRUE && long1 == ASCII_DC2)
            {
                //ibroker_post_message_to_ds( MSG_DC2, long1, long2 );
                ibroker_post_message_to_fg_thread(
                    MSG_DC2, long1, long2);

                return 0;
            }
            // ^s = Device Control 3 = 0x13
            // Some apps can use it as SAVE.
            if (ctrl_status == TRUE && long1 == ASCII_DC3)
            {
                //ibroker_post_message_to_ds( MSG_DC3, long1, long2 );
                ibroker_post_message_to_fg_thread(
                    MSG_DC3, long1, long2);

                return 0;
            }
            // ^t = Device Control 4 = 0x14
            if (ctrl_status == TRUE && long1 == ASCII_DC4)
            {
                //ibroker_post_message_to_ds( MSG_DC4, long1, long2 );
                ibroker_post_message_to_fg_thread(
                    MSG_DC4, long1, long2);
                return 0;
            }

            // ^v = Synchronous Idle = 22
            if (ctrl_status == TRUE && long1 == ASCII_SYN)
            {
                //ibroker_post_message_to_ds( MSG_PASTE, long1, long2 );
                ibroker_post_message_to_fg_thread(
                    MSG_PASTE, long1, long2);

                return 0;
            }

            // ^x = Cancel = 24
            if (ctrl_status == TRUE && long1 == ASCII_CAN)
            {
                //ibroker_post_message_to_ds( MSG_CUT, long1, long2 );
                ibroker_post_message_to_fg_thread(
                    MSG_CUT, long1, long2);
                return 0;
            }

            // ^z = Substitute - 26
            if (ctrl_status == TRUE && long1 == ASCII_SUB)
            {
                //ibroker_post_message_to_ds( MSG_UNDO, long1, long2 );
                ibroker_post_message_to_fg_thread(
                    MSG_UNDO, long1, long2);
                return 0;
            }

                // ...

                // [Teclas de digitação] 
                // (Inclusive com SHIFT)
                // Enviando teclas de digitação para o display server.
                // que está imprimindo na janela do tipo editbox 
                // com foco de entrada.
                // Mas ao mesmo tempo, a função wmRawkeyEvent pode ja ter
                // mandado teclas de digitação para stdin antes de chamar
                // essa rotina.

                // ?? #bugbug
                // No caso da combinação não ter sido tratada na rotina acima.
                // Enviamos combinação de [shift + tecla] de digitaçao.
                // Teclas de digitaçao sao processadas no tratador de keystrokes.

                // #test
                // NOT SENDING typing chars to the server for now.
                // Actually other routine bellow is also sanding it.
                // ibroker_post_message_to_ds( msg, long1, long2 )

            //debug_print ("wmProcedure: done\n");
            return 0;
            break;
        };
        break;

// ==============
// msg: Syskeyup
// liberadas: teclas de funçao
// syskeyup foi enviado antes pela função que chamou essa função.
// não existe combinação de tecla de controle e syskeyup.
    case MSG_SYSKEYUP:
        // Se nenhum modificador esta acionado,
        // entao apenas enviamos a tecla de funçao 
        // para o window server.
        // Send it to the window server.
        if( shift_status != TRUE &&
            ctrl_status != TRUE &&
            alt_status != TRUE )
        {
            return 0;
        }
        break;

// ==============
// msg: Syskeydown
// Pressionadas: teclas de funçao
// Se nenhum modificador esta acionado,
// entao apenas enviamos a tecla de funçao 
// para o window server.
// Send it to the window server.
// #bugbug:
// Esse tratamento é feito pela rotina que chamou
// essa rotina. Mas isso também pode ficar aqui.
        
    case MSG_SYSKEYDOWN:

        // #??
        // Não enviamos mensagem caso não seja combinação?
        if ( shift_status != TRUE && 
             ctrl_status != TRUE && 
             alt_status != TRUE )
        {
            return 0;
        }

        // Process a set of combinations.
        switch (long1){

            // Exibir a surface do console.
            case VK_F1:
                if (ctrl_status == TRUE){
                    // control + shift + F1
                    // Full ps2 initialization and launch the app.
                    // #danger: Mouse is not well implemented yet.
                    if( shift_status == TRUE){
                        //PS2_initialization();
                        //do_launch_app_via_initprocess(4001);
                        return 0;
                    }
                    do_launch_app_via_initprocess(4001);  //terminal
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77101, 0, 0 );
                }
                if (shift_status == TRUE){
                    //do_enter_embedded_shell(FALSE);
                    jobcontrol_switch_console(0);
                    //ibroker_post_message_to_ds( (int) 88101, 0, 0 );
                }
                return 0;
                break;

            case VK_F2:
                if (ctrl_status == TRUE){
                    do_launch_app_via_initprocess(4002);  //editor
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77102, 0, 0 );
                }
                if (shift_status == TRUE){
                    //do_enter_embedded_shell(FALSE);
                    jobcontrol_switch_console(1);
                    //ibroker_post_message_to_ds( (int) 88102, 0, 0 );
                }
                return 0;
                break;

            case VK_F3:
                if (ctrl_status == TRUE){
                    do_launch_app_via_initprocess(4003);  //doc
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77103, 0, 0 );
                }
                if (shift_status == TRUE){
                    //do_enter_embedded_shell(FALSE);
                    jobcontrol_switch_console(2);
                    //ibroker_post_message_to_ds( (int) 88103, 0, 0 );
                }
                return 0;
                break;

            case VK_F4:
                if (ctrl_status == TRUE){
                    do_launch_app_via_initprocess(4004);  //#pubterm
                    return 0;
                }
                // alt+f4: The vm handle this combination.
                // We can't use it on vms.
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77104, 0, 0 );
                    return 0;
                }
                if (shift_status == TRUE){
                    //do_enter_embedded_shell(FALSE);
                    jobcontrol_switch_console(3);
                    //ibroker_post_message_to_ds( (int) 88104, 0, 0 );
                }
                return 0;
                break;

            // Reboot
            case VK_F5:
                if (ctrl_status == TRUE){
                    //do_launch_app_via_initprocess(4005);
                    //ibroker_post_message_to_ds( 33888, 0, 0 ); //#TEST
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77105, 0, 0 );
                }
                if (shift_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 88105, 0, 0 );
                    //ipc_post_message_to_foreground_thread(
                    //   ??, 1234, 1234 );
                }
                return 0;
                break;

            // Send a message to the Init process.
            // 9216 - Launch the redpill application
            case VK_F6:
                if (ctrl_status == TRUE){
                    // do_launch_app_via_initprocess(4006);
                    return 0; 
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77106, 0, 0 );
                }
                if (shift_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 88106, 0, 0 );
                }
                return 0;
                break;

            // Test 1.
            case VK_F7:
                if (ctrl_status == TRUE){
                    //do_launch_app_via_initprocess(4007);
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77107, 0, 0 );
                }
                if (shift_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 88107, 0, 0 );
                }
                return 0;
                break;

            // Test 2.
            case VK_F8:
                if (ctrl_status == TRUE){
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77108, 0, 0 );
                }
                if (shift_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 88108, 0, 0 );
                    // MSG_HOTKEY=88 | 1 = Hotkey id 1.
                    ibroker_post_message_to_ds( (int) MSG_HOTKEY, 1, 0 );
                }
                return 0;
                break;

            case VK_F9:
                // Enter ring0 embedded shell
                if (ctrl_status == TRUE){
                    do_enter_embedded_shell(FALSE);
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77109, 0, 0 );
                }
                // [Shift+F9] - Reboot
                if (shift_status == TRUE){
                    do_reboot(0);
                }
                return 0;
                break;

            case VK_F10:
                // Exit ring0 embedded shell.
                if (ctrl_status == TRUE){
                    do_exit_embedded_shell();
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77110, 0, 0 );
                }
                if (shift_status == TRUE)
                {
                    bg_initialize(COLOR_KERNEL_BACKGROUND,TRUE);
                    show_slots();   //See: tlib.c
                    //pages_calc_mem();
                    //ibroker_post_message_to_ds( (int) 88110, 0, 0 );
                }
                return 0;
                break;

            case VK_F11:
                // Mostra informaçoes sobre as threads.
                if (ctrl_status == TRUE){
                    show_slots();
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77111, 0, 0 );
                }
                // [Shift+F11] - Safe reboot
                if (shift_status == TRUE){
                   do_reboot(0);
                }
                return 0;
                break;

            case VK_F12:
                // Mostra informaçoes sobre os processos.
                if (ctrl_status == TRUE){
                    show_process_information();
                    return 0;
                }
                if (alt_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 77112, 0, 0 );
                }

                // [SHIFT + F12]
                // Update all windows and show the mouse pointer.
                // IN: window, msg code, data1, data2.
                if (shift_status == TRUE){
                    //ibroker_post_message_to_ds( (int) 88112, 0, 0 );
                    ibroker_post_message_to_ds( (int) 75, 0, 0 );
                }
                return 0;
                break;

            default:
                // nothing
                return 0;
            }

// ==============
    default:
        return (int) -1;
        break;
    };

//unexpected_fail:
    return (int) -1;

fail:
    debug_print("__ProcessKeyboardInput: fail\n");
    return (int) -1;
}

// ----------------------------------------------
// wmRawKeyEvent:
// This is basically the low level support for the
// ps2 keyboard on Gramado OS.
// We are called from the embedded ps2 keyboard device driver.
// :: We are called, we do not read data from a file provided
// by the device driver.
// We post the message into the stdin file and into the
// control thread of the Window Server and sometimes
// we process the input before sending a message.
// ----------------------------------------------
// Envia uma mensagem de teclado para a janela com o 
// foco de entrada.
// Called by DeviceInterface_PS2Keyboard in ps2kbd.c
// Pega um scancode, transforma em caractere e envia 
// na forma de mensagem para a thread de controle associada 
// com a janela que tem o foco de entrada.
// #todo
// #importante
// Precisa conferir ke0 antes de construir a mensagem,
// para assim usar o array certo. ke0 indica o teclado estendido.
// #todo
// Na verdade é 'translate' and 'dispatch'.
// Cria o evento usando o rawbyte, traduz o raw byte para ascii,
// e por fim envia para o buffer da tty de teclado e para
// a thread do processo em foreground. Tudo depende do input mode.
// Called by the kdb device driver in ps2kbd.c.
// Is this the forground thread?
// #bugbug: Não estamos usando o parâmetro tid.
// Lembrando que numa interrupção de teclado,
// não temos o contexto salvo. Então não podemos chamar o
// scheduler. Mas podemos acionar uma flag
// que de alguma direção para o escalonador.
// Pega um scancode, transforma em caractere e envia na forma de mensagem
// para a thread de controle associada com a janela que tem o foco de entrada.
// + Build the message and send it to the thread's queue.
// This routine will select the target thread.
// + Or send the message to the input TTY.
// This way the foreground process is able to get this data.
// See: ps2kbd.c
// See: console.c
// IN: 
// device type, data.
// 1 = keyboard
// Call the event handler.
// Console interrupt
// Valid foreground thread.
// Handler for keyboard input.
// See: chardev/display/kgwm.c
// ##
// Nesse caso o driver esta chamando a rotina
// que lida com o evento. Mas o plano é apenas
// colocar os eventos de teclado em um arquivo
// que poderá ser aberto e lido pelo window server.
// In wmRawKeyEvent, if not in the embedded shell and 
// it’s a regular keydown, the ASCII byte is fed to stdin.
// IN:
// target thread, raw byte 

// Destinations
// Display server (DS) - for GUI/window management.
// Foreground app      - for application-level input.

// Foreground apps like (VT) should receive almost all keystrokes, 
// including control combinations.
// Display server should only receive global/system-level events 
// (like focus changes or hotkeys that affect the whole GUI).

// Called by DeviceInterface_PS2Keyboard() in ps2kbd.c.
// Right after the ps2 keyboard interrupt handler.
// Post keyboard event to the current foreground thread.

int 
wmRawKeyEvent( 
    unsigned char raw_byte_0,
    unsigned char raw_byte_1,
    unsigned char raw_byte_2,
    unsigned char raw_prefix )
{
    // Saving the values into a structure for future use.
    struct keyboard_raw_data_d raw_data;
    raw_data.raw0   = (unsigned char) raw_byte_0;
    raw_data.raw1   = (unsigned char) raw_byte_1;
    raw_data.raw2   = (unsigned char) raw_byte_2;
    raw_data.prefix = (unsigned char) raw_prefix;

// Who is the current virtual console?
    struct tty_d *target_tty;

// Flag for the moment were a key is released
    int fBreak = FALSE;

// #bugbug
// Sometimes we're sending data to multiple targets.
// Maybe its gonna depend on the input mode.

    unsigned char __sc = (raw_data.raw0 & KEYBOARD_KEY_MASK);
    int Prefix = (int) (raw_data.prefix & 0xFF);

// Prefix 0x00 ?
// For normal keys and
// For extended keys in Virtualbox, that doesn't use prefix.
// Let's check if it is extended keys and fake the prefix for 
// the use in the rest of the routine.

    // Is it extended key?
    int isExtendedKey = FALSE;
    if (Prefix == 0xE0)
        isExtendedKey = TRUE;
    if (Prefix == 0xE1)
        isExtendedKey = TRUE;
// #hack
// It's because Virtualbox is fancy enough to send 
// an extended keyboard value without a prefix.
    if (Prefix == 0x00)
    {
        isExtendedKey = FALSE;
        isExtendedKey = (int) is_extended_key(__sc);

        if (isExtendedKey == TRUE)
        {
            // Fake the raw values for the rest of this routine
            raw_data.raw0 = 0xE0;         // The raw0 is the prefix now
            raw_data.raw1 = raw_byte_0;   // The key didn't have a prefix.
            raw_data.raw2 = raw_byte_1;
    
            // Fake the prefix for the rest of this routine
            raw_data.prefix = 0xE0;
            Prefix = 0xE0;
        }

        // Special case. 
        // Its saying that its and extended key with the prefix 0x00.
        // QEMU / KVM / Bochs (and real hardware): uses prefixes
        // VirtualBox: Often flattens extended keys, dropping the 0xE0 prefix.
        // #quirk: VirtualBox drops the 0xE0 prefix on extended keys.
        // #ps: In Gramado right control is not extended
        // when the prefix is 0x00. (prefix 0x00 is an anomally.)
        unsigned char _vk = keymap_extended[__sc];
        if (_vk == VK_LCONTROL ||  _vk == VK_RCONTROL)
        {
            isExtendedKey = FALSE;
                
            raw_data.raw0 = raw_byte_0;         // The raw0 is the prefix now
            raw_data.raw1 = raw_byte_1;   // The key didn't have a prefix.
            raw_data.raw2 = raw_byte_2;
            
            raw_data.prefix = 0x00;
            Prefix = 0x00;
        }
    }

// Step 0 
// Declarações de variáveis.

    //struct te_d  *__p;
    //struct thread_d   *t;

    //unsigned long status = 0;
    //int msg_status = -1;
    //int save_pos = 0;

// Pegando o argumento e convertendo para ascii
    unsigned char Keyboard_RawByte  =0;
    unsigned char Keyboard_ScanCode =0;    // The scancode.

//==============
// [event block]
    //struct input_block_d input_block;
    int           Event_Message       = 0;  //arg2 - message number
    unsigned long Event_LongVK        = 0;  //arg3 - vk
    unsigned long Event_LongRawByte   = 0;  //arg4 - raw byte
    unsigned long Event_LongScanCode  = 0;  //arg4 - raw byte
    //===================

    int Status = -1;

// No keyborad device can send us input event.
    if (system_state != SYSTEM_RUNNING)
        goto fail;

//
// tty
//

    if (fg_console < 0 || fg_console > 3)
        panic("wmRawKeyEvent: fg_console");
    target_tty = (struct tty_d *) &CONSOLE_TTYS[fg_console];
    if (target_tty->magic != 1234)
        panic("wmRawKeyEvent: target_tty->magic");

// #test
// Not working yet.
    //struct thread_d *input_thread;
    //input_thread = (struct thread_d *) threadList[tid];
    //input_thread->quantum = 20;

//#todo
    //debug_print("xxxKeyEvent:\n");

    //if (tid<0 || tid >= THREAD_COUNT_MAX)
    //{
    //    debug_print("wmKeyEvent: tid\n");
    //    return (int) (-1);
    //}

// =============
// Step1
// Pegar o RawByte.
// O driver pegou o scancode e passou para a disciplina de linha 
// através de parâmetro.

    Keyboard_RawByte = raw_data.raw0;
    if (isExtendedKey == TRUE)
        Keyboard_RawByte = raw_data.raw1;

    if (Keyboard_RawByte == 0xFF){
        goto fail;
    }

// ================================================
// Make or Break?
// Um bit sinaliza o break, 
// que representa que a tecla foi liberada.

    // Released: Yes, it's a break.
    if ( (Keyboard_RawByte & BREAK_MASK) != 0 ){
        fBreak = TRUE;
    }
    // Pressed: It's not a break, it's a make.
    if ( (Keyboard_RawByte & BREAK_MASK) == 0 ){
        fBreak = FALSE;
    }

// ================================================
// Released: Yes, it's a break.

    if (fBreak == TRUE && isExtendedKey == FALSE)
    {
        //Keyboard_ScanCode = Keyboard_RawByte;
        Keyboard_ScanCode = raw_byte_0;

        // Clear the parity bit
        Keyboard_ScanCode &= KEYBOARD_KEY_MASK;

        unsigned char vk0 = keymap_normal[Keyboard_ScanCode];

        switch (vk0)
        {

            // Shift released
            case VK_LSHIFT:
            case VK_RSHIFT:
                shift_status = FALSE;  
                Event_Message = MSG_SYSKEYUP;
                break;

            // Control released
            case VK_LCONTROL:
            case VK_RCONTROL:
                //printk("VK_LCONTROL up\n");
                ctrl_status = FALSE;  
                Event_Message = MSG_SYSKEYUP;
                break;

            // Winkey released.
            case VK_LWIN:
            case VK_RWIN:
                winkey_status = FALSE;
                Event_Message = MSG_SYSKEYUP;
                break;
                
            // Alt released
            case VK_LALT:  //case VK_LMENU:
            //case VK_RMENU:
                alt_status = FALSE;  
                Event_Message = MSG_SYSKEYUP;
                break;

            // Control menu.
            // Application menu.
            case VK_APPS:  //case VK_CONTROL_MENU:
                //controlmenu_status = 0; //#todo
                Event_Message = MSG_SYSKEYUP;
                break;

            // Funções liberadas.
            case VK_F1: 
            case VK_F2: 
            case VK_F3: 
            case VK_F4:
            case VK_F5: 
            case VK_F6: 
            case VK_F7: 
            case VK_F8:
            case VK_F9: 
            case VK_F10: 
            case VK_F11: 
            case VK_F12:
                Event_Message = MSG_SYSKEYUP;
                break;

            // Not a system key,
            // just a regular keyup.
            default:
                Event_Message = MSG_KEYUP;
                break;
        };

        // ----------------------
        // Analiza: 
        // Se for do sistema usa o mapa de caracteres apropriado. 
        // Normal.
        
        /*
        if (Event_Message == MSG_SYSKEYUP)
        {
            // se liberada teclas de sistema como capslock ligado
            if (capslock_status == FALSE)
            { Event_LongVK = keymap_normal[Keyboard_ScanCode];   goto done; }
            // se liberada teclas de sistema como capslock desligado
            if (capslock_status == TRUE)
            { Event_LongVK = keymap_shift[Keyboard_ScanCode]; goto done; }
            // ...
        }
        */
        if (Event_Message == MSG_SYSKEYUP)
        {
            Event_LongVK = keymap_normal[Keyboard_ScanCode];
            goto done;
        }

        // Analiza: 
        // Se for tecla normal, pega o mapa de caracteres apropriado.
        // minúscula
        // Nenhuma tecla de modificação ligada.

        // #bugbug: some chars are not working
        // for keymap_shift[]
        // See: kbdabnt2.h
        /*
        if (Event_Message == MSG_KEYUP)
        {
            // Minúsculas.
            if (capslock_status == FALSE)
            { Event_LongVK = keymap_normal[Keyboard_ScanCode];   goto done; }
            // Maiúsculas.
            if (capslock_status == TRUE)
            { Event_LongVK = keymap_shift[Keyboard_ScanCode]; goto done; }
            // ...
        }
        */
        if (Event_Message == MSG_KEYUP)
        {
            unsigned char base = keymap_normal[Keyboard_ScanCode];
            int is_letter = ((base >= 'a' && base <= 'z') ||
                             (base >= 'A' && base <= 'Z'));
            int use_shift = FALSE;

            // That expression is a logical XOR: it is TRUE when exactly one of the two flags is TRUE.
            if (is_letter)
                use_shift = ((capslock_status == TRUE) != (shift_status == TRUE));
            else
                use_shift = (shift_status == TRUE);

            if (use_shift == TRUE)
                Event_LongVK = keymap_shift[Keyboard_ScanCode];
            else
                Event_LongVK = base;

            goto done;
        }

        // Nothing
        goto done;
    }

// ================================================
// Pressed: It's not a break, it's a make.

    if (fBreak != TRUE && isExtendedKey == FALSE)
    {
        //Keyboard_ScanCode = Keyboard_RawByte;
        Keyboard_ScanCode = raw_byte_0;
        // Clear the parity bit
        Keyboard_ScanCode &= KEYBOARD_KEY_MASK; 

        unsigned char vk1 = keymap_normal[Keyboard_ScanCode];

        switch (vk1)
        {
            // Shift pressed
            case VK_LSHIFT:
            case VK_RSHIFT:
                shift_status = TRUE;
                Event_Message = MSG_SYSKEYDOWN;
                break;

            // Control pressed
            case VK_LCONTROL:
            case VK_RCONTROL:
                //printk("VK_LCONTROL down\n");
                ctrl_status = TRUE;
                Event_Message = MSG_SYSKEYDOWN;
                break;

            // Winkey pressed
            case VK_LWIN:
            case VK_RWIN:
                winkey_status = TRUE; 
                Event_Message = MSG_SYSKEYDOWN;
                break;

            // Left alt pressed
            case VK_LALT:
                alt_status = TRUE;
                Event_Message = MSG_SYSKEYDOWN;
                break;

            // back space será tratado como tecla normal

            // #todo: tab,
            // tab será tratado como tecla normal por enquanto.

            // caps lock keydown
            // muda o status do capslock não importa o anterior.
            case VK_CAPSLOCK:
                if (capslock_status == FALSE){ 
                    capslock_status = TRUE; 
                    Event_Message = MSG_SYSKEYDOWN; 
                    //ps2kbd_led_status ^= KBD_LEDS_CAPSBIT;
                    break; 
                }
                if (capslock_status == TRUE){ 
                    capslock_status = FALSE; 
                    Event_Message = MSG_SYSKEYDOWN; 
                    //ps2kbd_led_status ^= KBD_LEDS_CAPSBIT;
                    break; 
                }
                break; 

            // num Lock.
            // Muda o status do numlock não importa o anterior.
            case VK_NUMLOCK:
                if (numlock_status == FALSE){
                    numlock_status = TRUE;
                    Event_Message = MSG_SYSKEYDOWN;
                    //ps2kbd_led_status ^= KBD_LEDS_NUMSBIT;
                    break;
                }
                if (numlock_status == TRUE){ 
                    numlock_status = FALSE;
                    Event_Message = MSG_SYSKEYDOWN; 
                    //ps2kbd_led_status ^= KBD_LEDS_NUMSBIT;
                    break; 
                }
                break;

            // Scroll Lock.
            // Muda o status do numlock não importa o anterior.
            case VK_SCROLLLOCK:  //case VK_SCROLL:
                if (scrolllock_status == FALSE){  
                    scrolllock_status = TRUE;
                    Event_Message = MSG_SYSKEYDOWN;
                    //ps2kbd_led_status ^= KBD_LEDS_SCRLBIT;
                    break;
                }
                if (scrolllock_status == TRUE){ 
                    scrolllock_status = FALSE;
                    Event_Message = MSG_SYSKEYDOWN; 
                    //ps2kbd_led_status ^= KBD_LEDS_SCRLBIT;
                    break; 
                }
                break;

            // Funções pressionadas.
            case VK_F1: 
            case VK_F2: 
            case VK_F3: 
            case VK_F4:
            case VK_F5: 
            case VK_F6: 
            case VK_F7: 
            case VK_F8:
            case VK_F9: 
            case VK_F10: 
            case VK_F11: 
            case VK_F12:
                Event_Message = MSG_SYSKEYDOWN;
                break;

            // Not a system key,
            // just a regular keydown.
            default:
                Event_Message = MSG_KEYDOWN;
                break;
        };

        // ----------------------
        // Teclas de sistema
        // Uma tecla do sistema foi pressionada ou liberada.
        /*
        if (Event_Message == MSG_SYSKEYDOWN)
        {   
            // se pressionamos teclas de sistema como capslock ligado
            if (capslock_status == FALSE)
            { Event_LongVK = keymap_normal[Keyboard_ScanCode];   goto done; }
            // se pressionamos teclas de sistema como capslock desligado
            if (capslock_status == TRUE || shift_status == TRUE)
            { Event_LongVK = keymap_shift[Keyboard_ScanCode];    goto done; }
            // ...
        }
        */
        if (Event_Message == MSG_SYSKEYDOWN)
        {
            // System keys (shift, ctrl, alt, capslock, F-keys...) have the same
            // VK regardless of modifiers, so always use the normal map.
            Event_LongVK = keymap_normal[Keyboard_ScanCode];
            goto done;
        }

        // ----------------------
        // Teclas de digitaçao
        // Uma tecla normal foi pressionada ou liberada mensagem de digitação.
        /*
        if (Event_Message == MSG_KEYDOWN)
        {
            // Minúsculas
            if (capslock_status == FALSE && shift_status == FALSE)
            { 
                Event_LongVK = keymap_normal[Keyboard_ScanCode];

                // #test
                // We send a combination event, and the ascii char.
                // But for stdin we send just the ascii char.
                if (ctrl_status == TRUE)
                    Event_LongVK = keymap_ctrl[Keyboard_ScanCode];

                goto done; 
            }
            // Maiúsculas
            if (capslock_status == TRUE || shift_status == TRUE)
            {
                Event_LongVK = keymap_shift[Keyboard_ScanCode];

                // #test
                // We send a combination event, and the ascii char.
                // But for stdin we send just the ascii char.
                if (ctrl_status == TRUE)
                    Event_LongVK = keymap_ctrl[Keyboard_ScanCode];

                goto done;
            }
            // ...
        }
        */
        if (Event_Message == MSG_KEYDOWN)
        {
            unsigned char base = keymap_normal[Keyboard_ScanCode];
            int is_letter = ((base >= 'a' && base <= 'z') ||
                             (base >= 'A' && base <= 'Z'));
            int use_shift = FALSE;

            if (is_letter)
            {
                // Letters: capslock XOR shift
                use_shift = ((capslock_status == TRUE) != (shift_status == TRUE));
            }
            else
            {
                // Digits, punctuation, etc.: shift only
                use_shift = (shift_status == TRUE);
            }

            if (use_shift == TRUE)
                Event_LongVK = keymap_shift[Keyboard_ScanCode];
            else
                Event_LongVK = base;

            // Ctrl combinations override everything.
            // We send a combination event, and the ascii char.
            // But for stdin we send just the ascii char.
            if (ctrl_status == TRUE)
                Event_LongVK = keymap_ctrl[Keyboard_ScanCode];

            goto done;
        }

        // Nothing
        goto done;
    }

//
// == Dispatch ========
//

// Done. Let's send it to the right queue. Display server or 
// foreground thread. Send it also to the tty.

done:

    // Fixing the rawbyte to fit in the message arg.
    Event_LongRawByte  = (unsigned long) (Keyboard_RawByte  & 0x000000FF);
    Event_LongScanCode = (unsigned long) (Event_LongRawByte & 0x0000007F);
    //printk("raw=%d sc=%d\n",Event_LongRawByte,Event_LongScanCode);

// ------------------------------------
// It's an extended keyboard key.
// Send combination keys to the display server.
// #todo: 
// Extended-key prefix handling must happen 
// before you reject zero-mapped scancodes.

    int fPause = FALSE;
    int is_break = FALSE;

    // Pause make (press): E1 1D 45
    if ( raw_data.raw0 == 0xE1 && 
         raw_data.raw1 == 0x1D && 
         raw_data.raw2 == 0x45)
    {
        Event_Message = MSG_SYSKEYDOWN;
        Event_LongVK = VK_PAUSEBREAK;
        Event_LongRawByte = 0;
        fPause = TRUE;
    }
    // Pause break (release): E1 9D C5
    if (
         raw_data.raw0 == 0xE1 && 
         raw_data.raw1 == 0x9D && 
         raw_data.raw2 == 0xC5)
    {
        Event_Message = MSG_SYSKEYUP;
        Event_LongVK = VK_PAUSEBREAK;
        Event_LongRawByte = 0;
        fPause = TRUE;
    }

// For extended keys the raw byte is not the first anymore.
// Lets check the is_break condition against the second byte now.
    if (Prefix == 0xE0 || Prefix== 0xE1)
    {
        // Not a pause/break key
        if (fPause != TRUE)
        {
            is_break = (raw_data.raw1 & 0x80) ? TRUE : FALSE;
            if (is_break == TRUE){
                Event_Message = MSG_SYSKEYUP;
            } else {
                Event_Message = MSG_SYSKEYDOWN;
            }
            Event_LongRawByte  =  raw_data.raw1;
            Event_LongScanCode = (unsigned long) ( raw_data.raw1 & 0x0000007F);
            // Get the vk from the kbdmap for extended keyboards
            Event_LongVK       = keymap_extended[Event_LongScanCode]; 
        }

        // #debug
        //printk("Before: pref=%x rc={%x} sc={%x} vk={%x}\n", 
            //Prefix, Event_LongRawByte, Event_LongScanCode, Event_LongVK );

        Status = 
            (int) __ProcessExtendedKeyboardKeyStroke(
                (int) Prefix,
                (int) Event_Message, 
                (unsigned long) Event_LongVK,
                (unsigned long) Event_LongRawByte,
                (unsigned long) Event_LongScanCode );
        return (int) Status;
    }

    // #debug
    //printk("Prefix=%d vk={%x} rc={%x} sc={%x}\n", 
        //Prefix, Event_LongVK, Event_LongRawByte, Event_LongScanCode );

/*
// #todo
// This orutine is working fine for Virtualbox ...
// But its a message. We need some elegant solution.
// #ps: Virtualbox do not use the right prefix in the case of 
// extended keyboard ... the prefix is 0.
// ++
// ========================================================
// #hackhack
// Extended keyboard for Virtualbox

    int vb_fPause = FALSE;
    int vb_is_break = FALSE;

    int           vb_Prefix = 0;
    int           vb_Event_Message      = 0;  //arg2 - message number
    unsigned long vb_Event_LongVK       = 0;  //arg3 - vk
    unsigned long vb_Event_LongRawByte  = 0;  //arg4 - raw byte
    unsigned long vb_Event_LongScanCode = 0;  //arg4 - raw byte

    // Pause make (press): E1 1D 45
    if (raw_byte_1 == 0x1D && raw_byte_2 == 0x45)
    {
        vb_Event_Message = MSG_SYSKEYDOWN;
        vb_Event_LongVK = VK_PAUSEBREAK;
        vb_Event_LongRawByte = 0;
        vb_fPause = TRUE;
    }
    // Pause break (release): E1 9D C5
    if (raw_byte_1 == 0x9D && raw_byte_2 == 0xC5)
    {
        vb_Event_Message = MSG_SYSKEYUP;
        vb_Event_LongVK = VK_PAUSEBREAK;
        vb_Event_LongRawByte = 0;
        vb_fPause = TRUE;
    }

    // Not a pause/break key
    // In the context of virtuabox
    if (vb_fPause != TRUE)
    {
        vb_is_break = (raw_byte_1 & 0x80) ? TRUE : FALSE;
        if (vb_is_break == TRUE){
            vb_Event_Message = MSG_SYSKEYUP;
        } else {
            vb_Event_Message = MSG_SYSKEYDOWN;
        }
        vb_Event_LongRawByte  = raw_byte_1;
        vb_Event_LongScanCode = (unsigned long) (raw_byte_1 & 0x0000007F);
        // Get the vk from the kbdmap for extended keyboards
        vb_Event_LongVK       = keymap_extended[vb_Event_LongScanCode]; 
    }

    Status = 
        (int) __ProcessExtendedKeyboardKeyStroke(
            (int) 0xE0,
            (int) vb_Event_Message, 
            (unsigned long) vb_Event_LongVK,
            (unsigned long) vb_Event_LongRawByte,
            (unsigned long) vb_Event_LongScanCode );
// ===============================================================
// --
*/

/*
// #test:
// We got to allow it if we want Control + ASCII_NUL.
// ^@
// Unmapped scancode
// It's ok to simply return
    if (Event_LongVK == 0)
    {
        return 0;
    }
*/

// ==================================
// Coloca no arquivo stdin.
// Envia para a thread de controle do window server.
// Colocamos no arquivo somente se não estivermos no modo console.
// Coloca no arquivo stdin.
// Somente ascii.
// #todo: Nesse caso da pra enviar os primeiros ascii
// que representam comandos.
// Nenhuma tecla de controle esta acionada,
// então vamos colocar a tecla no arquivo de input.
// Somente keydown. (make).
// Envia para a thread de controle do window server.
// Todo tipo de tecla.
// Se uma tecla de controle estiver acionada,
// então não mandamos o evento para a thread,
// pois vamos chamar o procedimento local e
// considerarmos a combinação de teclas, 
// antes de enviarmos o evento.
// O estado de capslock não importa aqui.
// see: kstdio.c for kstdio_feed_stdin.

// ASCII Codes (0x00~0x7F)
// Extended ASCII Codes (0x80~0xFF)

    // ASCII for the tty system 
    int __int_ASCII = (int) (Event_LongVK & 0xFF);

    // Converting RETURN to LF for the tty system.  
    if (Event_LongVK == VK_RETURN)
        __int_ASCII = ASCII_LF;  // Line Feed

    int wbytes = 0;  //written bytes.

// ==========================================
// Inside the embedded shell.
// Process and return.
// 1. Embedded shell takes priority
    if (InputBrokerInfo.shell_flag == TRUE)
    {
        Status = 
            (int) __consoleProcessKeyboardInput(
                  (int) Event_Message,
                  (unsigned long) Event_LongVK,
                  (unsigned long) Event_LongScanCode );

        return (int) Status;
    }

// ==========================================
// Not in the embedded shell.
// Dispatch!

/*
// Is it a combination of not?
    int isCombination = FALSE;
    if (alt_status == TRUE || ctrl_status == TRUE || shift_status == TRUE)
    {
        isCombination = TRUE;
    }
*/


// Is it a combination or not?
// Ctrl and Alt always make a combination.
// Shift only makes a combination for system keys (Shift+Fn hotkeys).
// Shift + typing key is just a modified character: deliver it normally.
    int isCombination = FALSE;

    // #ps: Control and Alt are always combination
    if (ctrl_status == TRUE || alt_status == TRUE)
        isCombination = TRUE;

    // #ps: Shift is combination only with system messages.
    if (shift_status == TRUE)
    {
        if (Event_Message == MSG_SYSKEYDOWN || Event_Message == MSG_SYSKEYUP)
        {
            isCombination = TRUE;
        }
    }


// ------------------------------
// Process the event using the system's window procedures.
// It can use the kernel's virtual console or
// send the event to the loadable window server.
// See: kgwm.c
// ##
// Acho que esses são os aceleradores de teclado.
// Então essa rotina somente será chamada se 
// os aceleradores de teclado estiverem habilitados.
// #todo
// precisamos de uma flag que indique que isso deve ser feito.

// Uma flag global poderia nos dizer se devemos ou não
// processar algumas combinações. Mas o sistema deve
// sim processar algumas combinações, independente dos aplicativos.
// Como a chamada aos consoles do kernel ou control+alt+del.

    // #todo
    // When we don't need to process the input?

// Process input outside the kernel console.
// :: keystrokes when we are in ring0 shell mode.
// queue:: (combinations)
// #bugbug
// Here we're outside the console, so we need to call another worker.

// ===================================
// Combinations
// 2. Process combinations internally (Ctrl, Alt, Shift)
    //if ( alt_status == TRUE || ctrl_status == TRUE || shift_status == TRUE )
    if  (isCombination == TRUE)
    {
        Status = 
            (int) __ProcessKeyboardInput(
                    (int) Event_Message,
                    (unsigned long) Event_LongVK,
                    (unsigned long) Event_LongScanCode );

        return (int) Status;
    }

// ===================================
// Not a combination
// Send break and make keys to the window server.
// Not a combination key, so return 
// without calling the local procedure.
// It returns
// 3. Plain keydown → send outward to valid targets


// #test
// Fullscreen Exclusive mode (Games)
    if (isCombination != TRUE)
    {
        if (InputBrokerInfo.fullscreen_exclusive == TRUE)
        {
            ibroker_post_message_to_fg_thread(
                Event_Message, 
                Event_LongVK, 
                Event_LongScanCode );
            return 0;
        }
    }

    //if ( alt_status != TRUE && ctrl_status != TRUE && shift_status != TRUE )
    if (isCombination != TRUE)
    {

        // Send it to the tty associated with stdin.
        // Only the foreground thread can read this.
        if (InputTargets.target_stdin == TRUE)
        {
            if (Event_Message == MSG_KEYDOWN){
                wbytes = (int) ibroker_send_ascii_to_stdin((int) __int_ASCII);
            }
        }

       // ds thread queue
        if (InputTargets.target_thread_queue == TRUE)
        {

            // Let's send only the function keys to the display server,
            // not the other ones. In order to be used by the window manager.
            // Make and Break.

            if (Event_Message == MSG_SYSKEYDOWN || Event_Message == MSG_SYSKEYUP)
            {
                // F11
                // Intercepted by Broker.
                // Converted into a fullscreen toggle event.
                // Sent directly to the Display Server.
                // Not delivered to apps.
                if (Event_LongVK == VK_F11)
                {
                    ibroker_post_message_to_ds(
                        Event_Message, 
                        Event_LongVK,
                        Event_LongScanCode );
                    return 0;
                }

                // F1–F10, F12
                // Delivered to the foreground app.
                switch (Event_LongVK){
                    case VK_F1: 
                    case VK_F2: 
                    case VK_F3: 
                    case VK_F4:
                    case VK_F5: 
                    case VK_F6: 
                    case VK_F7: 
                    case VK_F8:
                    case VK_F9: 
                    case VK_F10: 
                    case VK_F12:
                        // Send it to the gui-app if the foreground thread 
                        // associated with it is valid.
                        if ( foreground_thread > 0 && foreground_thread < THREAD_COUNT_MAX )
                        {
                            ipc_post_message_to_tid(
                                (tid_t) __HARDWARE_TID, 
                                (tid_t) foreground_thread,
                                Event_Message, 
                                Event_LongVK, 
                                Event_LongScanCode );
                            return 0;
                        }
                        break;
                    return 0;
                };

                return 0;
            }

            // ds queue:: 
            // regular keys, not combinations.
    
            // #test
            // NOT SENDING typing chars to the display server for now.
            // Thais is why the ds is not printing the typed chars
            // in the editbox anymore.

            // #test:
            // Reativating this.
            // Sending typed keys to the display server.
            // Remember: We are also sending it to other apps via stdin.
            // #todo: Maybe the display server needs to ignore these keys sometimes.
                
            // #bugbug
            // What are the types we're sending here
            // Existing behavior: send to display server

            // #debug
            //printk("vk=%d sc=%d\n",Event_LongVK,Event_LongScanCode);

            // Special tratment for tab key
            if (Event_LongVK == VK_TAB)
            {
                int ItWantsTAB = FALSE;
                ItWantsTAB = (int) ibroker_app_wants_event( 
                        foreground_thread, MSG_KEYDOWN, VK_TAB );
                if (ItWantsTAB == TRUE)
                {
                    // TARGET: GUI APP
                    ibroker_post_message_to_fg_thread(
                        Event_Message, 
                        Event_LongVK, 
                        Event_LongScanCode );
                
                    // Return in the case of TAB events.
                    // This way we do not send it to the server too.
                    return 0;
                }

                // TARGET: DS
                ibroker_post_message_to_ds(
                    Event_Message, Event_LongVK, Event_LongScanCode );
                return 0;
            }

            // #test
            // 0x1B is the scancode for the ESCAPE key for now, not VK_SCAPE.
            // if (Event_LongVK == 0x1B || Event_LongVK == VK_ESCAPE)
            if (Event_LongVK == 0x1B)
            {
                printk("ibroker: Testing 0x1B \n");

                int ItWantsEsc = FALSE;
                ItWantsEsc = 
                    (int) ibroker_app_wants_event( 
                        foreground_thread, MSG_KEYDOWN, VK_ESCAPE );

                if (ItWantsEsc == TRUE)
                {
                    // TARGET: GUI APP
                    ibroker_post_message_to_fg_thread(
                        Event_Message, 
                        VK_ESCAPE,  //Event_LongVK, 
                        Event_LongScanCode );
                }

                return 0;
            }

            // For the other events we're still sending for both, app and server.

            // TARGET: GUI APP
            ibroker_post_message_to_fg_thread(
                Event_Message, 
                Event_LongVK, 
                Event_LongScanCode );

            // TARGET: DS
            ibroker_post_message_to_ds(
                Event_Message, Event_LongVK, Event_LongScanCode );
        }

        // Returns when its not a combination
        return 0;
    } // END: NOT COMBINATION

fail:
    return (int) -1;
}

// ----------------------------------------------
// wmMouseEvent:
// This is basically the low level support for the
// ps2 mouse on Gramado OS.
// We are called from the embedded ps2 mouse device driver.
// :: We are called, we do not read data from a file provided
// by the device driver.
// We post the message into the stdin file and into the
// control thread of the widnow server and sometimes
// we process the input before sending a message.
// ----------------------------------------------
// For mouse events, see: window.h
// #todo: change parameters.
// we need more information about the mouse event.
// called by __ps2mouse_parse_data_packet in ps2mouse.c
//  Post mouse events only to the window server's control thread.
// #todo
// Se uma tecla de controle estiver precionada,
// então podemos enviar o status das teclads de controle
// atraves do segundo long.

// Called by __ps2mouse_parse_data_packet() in ps2mouse.c.
// Right after the ps2 mouse interrupt handler.

int 
wmMouseEvent(
    int event_id, 
    long long1, 
    long long2,
    long long3,
    long long4 )
{
    int Status = -1;
    //static long old_x=0;
    //static long old_y=0;

// data:
    unsigned long button_number = (unsigned long) (long1 & 0xFFFF);
    //unsigned long ? = long2;

    unsigned long deviceWidth = (unsigned long) screenGetWidth();
    unsigned long deviceHeight = (unsigned long) screenGetHeight();
    deviceWidth  = (unsigned long) (deviceWidth & 0xFFFF);
    deviceHeight = (unsigned long) (deviceHeight & 0xFFFF);
    if (deviceWidth == 0 || deviceHeight == 0){
        panic("wmMouseEvent: w h\n");
    }

// No mouse device can send us input event yet
    if (system_state != SYSTEM_RUNNING)
        goto fail;

// Parameters:
    if (event_id < 0){
        goto fail;
    }

// ====================================
// mouse move events:

    int use_kernelside_mouse_drawing = FALSE;
    use_kernelside_mouse_drawing = 
        (int) ibroker_get_kernelside_mouse_drawing_status();

    //printk ("w:%d h:%d\n",deviceWidth, deviceHeight);
    //printk ("x:%d y:%d\n",long1, long2);
    //while(1){}

// #test
// Draw rectangle.
// #todo #bugbug
// Isso está falhando ...
// Existe algum problema na rotina de retângulo
// que gera PF. Provavelmente é alguma coisa na
// tipagem de algumas variáveis ... pois esse
// é um código portado da arquitetura de 32bit 
// para a arquitetura de 64bit.
// IN: window pointer, event id, x, y.

    // The relative values
    unsigned long rel_long1 = 0;
    unsigned long rel_long2 = 0;

    if (event_id == MSG_MOUSEMOVE)
    {
        // Limits
        if (long1 < 1){ long1=1; }
        if (long2 < 1){ long2=1; }
        if (long1 >= deviceWidth) { long1 = (deviceWidth-1);  }
        if (long2 >= deviceHeight){ long2 = (deviceHeight-1); }

        mouse_x = (unsigned long) long1;
        mouse_y = (unsigned long) long2;

        // #test
        // Displaying the mouse pointer using 
        // kernel-side drawing routines.
        // see: bldisp.c
        if (use_kernelside_mouse_drawing == TRUE)
        {
            // #todo
            // Actually who needs to draw the pointer
            // is the GPU.
    
            // Update mouse position
            bldisp_update_mouse_position(long1, long2, 0, 0);

            // Display mouse cursor
            bldisp_display_mouse_cursor();

            // Hit-testing
            // #todo:
            // It tells us what is the wproxy window the mouse is onto.
            // The thread associated with this wproxy window receives 
            // the message.
            wproxy_hit_test00(long1, long2);

            // #test
            // Sending mouse move to the app
            //ibroker_post_message_to_fg_thread(
                //event_id, (unsigned long) long1, (unsigned long) long2 );

            // Client area hit → send to the app (relative coordinates).
            // Non‑client area hit → send to the server (absolute coordinates).

            // Send it to the target app
            if (window_hover != NULL)
            {
                if (window_hover->magic == 1234)
                {
                    // Inside the frame, 
                    // send absolute values to the display server.
                    if (window_hover->hit_area == HIT_FRAME){

                        rel_long1 = long1 - window_hover->l;
                        rel_long2 = long2 - window_hover->t;

                        // Update also the relative values
                        bldisp_update_mouse_position(long1, long2, rel_long1, rel_long2);

                        ipc_post_message_to_ds(event_id, rel_long1, rel_long2);
                        return 0;

                    // Inside the client area, 
                    // send relative values to the application.
                    } else if (window_hover->hit_area == HIT_CLIENT){

                        // Good for regular apps
                        // For regular app windows, 
                        // the correct relative calculation is this.
                        rel_long1 = long1 - (window_hover->l + window_hover->ca_l);
                        rel_long2 = long2 - (window_hover->t + window_hover->ca_t);

                        // Update also the relative values
                        bldisp_update_mouse_position(long1, long2, rel_long1, rel_long2);

                        // printk("client: %d\n", window_hover->owner.tid);
                        ipc_post_message_to_tid(
                            (tid_t) __HARDWARE_TID, 
                            (tid_t) window_hover->owner.tid,
                            event_id, 
                            (unsigned long) rel_long1, 
                            (unsigned long) rel_long2 );

                        return 0;

                    // Send it only to the taskbar
                    // #todo: This is still a work in progress
                    } else if (window_hover->hit_area == HIT_DESKTOP) {

                        rel_long1 = long1;
                        rel_long2 = long2;

                        // Update also the relative values
                        // bldisp_update_mouse_position(long1, long2, rel_long1, rel_long2);

                        if (window_hover != window_shell)
                            return 0;

                        // We need more parameters for this kind of message.
                        // We need to change the event loop 
                        // in taskbar in order to handle the extra parameters
                        
                        //ipc_post_message_to_tid(
                            //(tid_t) __HARDWARE_TID, 
                            //(tid_t) window_hover->owner.tid,
                            //event_id, 
                            //(unsigned long) rel_long1, 
                            //(unsigned long) rel_long2 );

                        //ipc_post_message_to_tid2 (
                        //    (tid_t) __HARDWARE_TID, 
                        //    (tid_t) window_hover->owner.tid,
                        //    event_id, 
                        //    (unsigned long) rel_long1, 
                        //    (unsigned long) rel_long2,
                        //    1234,
                        //    4321 );

                        return 0;

                    } else {
                        // Abort?
                        return 0;
                    };
                }
            }

            return 0;
        }

        // #test
        // No caso de MSG_MOUSEMOVE, podemos checar se
        // a última mensagem na fila é também um MSG_MOUSEMOVE.
        // Nesse caso podemos apenas alterar os valores 
        // na mensagem ja postada, ao invés de postar uma nova.
        // O window server ficaria apenas com a posição atual.

        if (use_kernelside_mouse_drawing != TRUE){
            ibroker_post_message_to_ds(
                event_id, (unsigned long) long1, (unsigned long) long2 );
        }

        // #test
        // Sending mouse move to the app
        //ibroker_post_message_to_fg_thread(
            //event_id, (unsigned long) long1, (unsigned long) long2 );

        // #test
        // Improve the performance of the display server.

        //printk("Move %d %d\n", long1, long2);

        return 0;
    }

// ====================================
// Button events:
// Buttons:
// Pressionado ou liberado.
// Post message.
// #todo
// Se uma tecla de controle estiver precionada,
// então podemos enviar o status das teclads de controle
// atraves do segundo long.
// IN: window pointer, event id, button number. button number.
// #todo: Send control keys status.

    if ( event_id == MSG_MOUSEPRESSED || 
         event_id == MSG_MOUSERELEASED )
    {
        if (use_kernelside_mouse_drawing == TRUE)
        {

            //if (event_id == MSG_MOUSERELEASED)
            //{

                /*
                // #test: Send mouse button events to the foreground thread.
                // TARGET: GUI APP
                // Sending it to the fg thread. Actually we gotta 
                // send it to the thread associated
                // with the window that is under the mouse pointer.
                ibroker_post_message_to_fg_thread(
                    event_id, // Event_Message, 
                    button_number, // Event_LongVK, 
                    button_number // Event_LongScanCode 
                );
                */

                // #test: Send it to the target app
                if (window_hover != NULL)
                {
                    if (window_hover->magic == 1234)
                    {
                        // Inside the frame, send message to the server.
                        if (window_hover->hit_area == HIT_FRAME)
                        {

                            rel_long1 = long3 - (window_hover->l + window_hover->ca_l);
                            rel_long2 = long4 - (window_hover->t + window_hover->ca_t);

                            if (DisplayServerInfo.initialized != TRUE){
                                return 0;  //goto fail;
                            }

                            //ibroker_post_message_to_ds( 
                                //event_id, 
                                //button_number, 
                                //button_number );

                            ipc_post_message_to_tid2(
                                (tid_t) __HARDWARE_TID, 
                                (tid_t) DisplayServerInfo.tid,  //window_hover->owner.tid,
                                event_id, 
                                (unsigned long) button_number, 
                                (unsigned long) button_number,
                                (unsigned long) rel_long1,  // long3
                                (unsigned long) rel_long2   // long4 
                                );

                            return 0;
                        }

                        // Inside the client area, send message to the app.
                        if (window_hover->hit_area == HIT_CLIENT)
                        {

                            //printk("send mouse release %d\n",window_hover->owner.tid);

                            // Good for regular apps
                            // For regular app windows, 
                            // the correct relative calculation is this.
                            rel_long1 = long3 - (window_hover->l + window_hover->ca_l);
                            rel_long2 = long4 - (window_hover->t + window_hover->ca_t);

                            /*
                            ipc_post_message_to_tid(
                                (tid_t) __HARDWARE_TID, 
                                (tid_t) window_hover->owner.tid,
                                event_id, 
                                (unsigned long) button_number, 
                                (unsigned long) button_number );
                            */

                            ipc_post_message_to_tid2(
                                (tid_t) __HARDWARE_TID, 
                                (tid_t) window_hover->owner.tid,
                                event_id, 
                                (unsigned long) button_number, 
                                (unsigned long) button_number,
                                (unsigned long) rel_long1,  // long3
                                (unsigned long) rel_long2   // long4 
                                );

                            return 0;
                        }
                    }
                }
            //}

            return 0;
        }

        //ibroker_post_message_to_ds( event_id, button_number, button_number );
        return 0;
    }

done:
    return 0;
fail:
    return (int) -1;
}

// It goes directly to the display server.
// It's not processed by the kernel.
int wmKeyboardEvent(int event_id, long long1, long long2)
{

// Nobody can send us keyboard input event yet.
    if (system_state != SYSTEM_RUNNING)
        goto fail;

// Parameters:
    if (event_id < 0)
        goto fail;

// #todo:
// What are the valid events?
// Use switch()

    ibroker_post_message_to_ds(
            event_id, 
            (unsigned long) long1, 
            (unsigned long) long2 );

    return 0;
fail:
    return (int) -1;
}

// Called by DeviceInterface_PIT() in pit.c.
// Right after the the timer interrupt handler.
int wmTimerEvent(int signature)
{

// Timers can't send us timer events yet.
    if (system_state != SYSTEM_RUNNING)
        goto fail;

// Parameters:
    if (signature != 1234){
        goto fail;
    }

// #test
// Master timer.
// After 1 Sec.
    if ((jiffies % JIFFY_FREQ) == 0){
        ibroker_post_message_to_ds( MSG_TIMER, 1234, jiffies );
    }

    //return 0;

/*
//#test
// Polling ps2
    if ( (jiffies % (16)) == 0 )
    {
        PS2Keyboard.use_polling=TRUE;
        PS2Keyboard.irq_is_working=FALSE;
        ps2kbd_poll();

        PS2Mouse.use_polling=TRUE;
        PS2Mouse.irq_is_working=FALSE;
        ps2mouse_poll();
    }
*/

/*
//--------------------
// It is time to flush the dirty rectangles
// in the window server.
// 1000/16*4 = 15,625 fps.
// #test 60fps com o pit a 1000.
// 1000/16*1 = 62.5
// 1000/16*2 = 31,25
// 1000/16*3 = 20,83
// 1000/16*4 = 15,625
// ::: Reset callback stuff.
// Reconfigura os dados sobre o callback.
// #todo: Podemos ter uma estrutura para eles.
// Acho que o assembly importa esses valores,
// e é mais difícil importar de estruturas.

    if (CallbackEventInfo.initialized != TRUE)
        return 0;

    if (CallbackEventInfo.initialized == TRUE)
    {
        // reinitialize callback based on the saved value.
        if ( CallbackEventInfo.r3_procedure_address != 0 )
        {
            setup_callback(CallbackEventInfo.r3_procedure_address);
        }
    }
//--------------------
*/
    return 0;

fail:
    return (int) -1;
}

// Called by:
// + phase 0: VirtualConsole_early_initialization() in console.c
// + phase 1: deviceinit() in kmain.c
int ibroker_initialize(int phase)
{
    if (phase == 0){
        InputBrokerInfo.shell_flag = FALSE;
        InputBrokerInfo.fullscreen_exclusive = FALSE;
        // ...
        InputBrokerInfo.initialized = TRUE;
    } else if (phase == 1){

        // printk("Setup keymaps\n");

        // Setup the keymaps

        // PT-BR: abnt2 keyboards
        kbdmaps_set_keymap(
            (unsigned char *) map_abnt2,       // Normal
            (unsigned char *) shift_abnt2,     // Shift
            (unsigned char *) ctl_abnt2,       // Control
            NULL,                              // Altgr #todo
            (unsigned char *) extended_abnt2   // Extended
        );

        /*
        // EN-US: American keyboard
        // #todo: The code is not integrated yet into the kernel
        kbdmaps_set_keymap(
            (unsigned char *) map_us,
            (unsigned char *) shift_us,
            (unsigned char *) ctl_us,
            (unsigned char *) altgr_us,
            (unsigned char *) extended_us
        );
        */

        /*
        // ES-LA: Latin america keyboard
        // #todo: The code is not integrated yet into the kernel
        kbdmaps_set_keymap(
            (unsigned char *) map_latam,
            (unsigned char *) shift_latam,
            (unsigned char *) ctl_latam,
            (unsigned char *) altgr_latam,
            (unsigned char *) extended_latam
        );
        */

    } else {
        // return (int) -1;
    };

// #test
// kernel-side mouse pointer drawing
// Set flag

    //ibroker_use_kernelside_mouse_drawing(TRUE);
    ibroker_use_kernelside_mouse_drawing(FALSE);

    // ...

    return 0;
}


// main.c
// Gramado OS client-side GUI app with Restart and Shutdown buttons.
// Created by Fred Nora (example by Copilot).

// rtl
#include <types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <math.h>
#include <netdb.h>
#include <netinet/in.h>
//#include <arpa/inet.h>
#include <sys/socket.h>
#include <rtl/gramado.h>

// The client-side library
#include <gws.h>

// #test
// The client-side library
#include <libgui.h>

#include "power.h"

static int toggle_flag = 0;

// static int isTimeToQuit = FALSE;

// Global display pointer
struct gws_display_d *Display;

struct dccanvas_d *dc00;  // shared dc

static unsigned long __sh_flags = 0;


struct ui_component_d *uic_button_restart;    // id 0
struct ui_component_d *uic_button_shutdown;   // id 1
struct ui_component_d *uic_footer;            // id 2
// struct ui_component_d *uic_eb;                // id 


struct button_info_d
{
    int button_id;

    // #test
    int uic_id;  // The id of the ui component associated with this button.

// This is the window id that represents the icon.
    int wid;

// Absolute values
    unsigned long absolute_left;
    unsigned long absolute_top;
    unsigned long width; 
    unsigned long height;

// Relative values
    unsigned long left;
    unsigned long top;

// The state of the icon, it also represents
// the state of the client application.
// (running, minimized, etc.).
    int state;
};
static struct button_info_d  MyButton_Restart;
static struct button_info_d  MyButton_Shutdown;

static int __hover_button_id = -1;  // Invalidate

//
// BMP
//

struct bmp_cache_d *icon00_cache;
#define BMP_X  32
#define BMP_Y  32
#define BMP_SCALE_FACTOR  5
const char *bmp_path = "#folder.bmp";

// -----------------

// Window IDs
static int main_window     = -1;
// static int restart_button  = -1;
// static int shutdown_button = -1;

static int __paint_is_needed = FALSE;

// Default responder (button to trigger on Enter)
static int default_responder = -1;

static void set_default_responder(int wid);
static void switch_responder(int fd);
static void trigger_default_responder(int fd);

static void on_button_pressed(int button_id);
static void on_button_released(int button_id);
static void on_button_clicked(int button_id);

static int __hit_test_button(unsigned long rel_mx, unsigned long rel_my);
static void update_children(int fd);

// =====================================================


/**
 * Generic syscall stub for x86_64.
 * num   The syscall number (placed in rax)
 * arg1  First argument (placed in rdi)
 * arg2  Second argument (placed in rsi)
 * arg3  Third argument (placed in rdx)
 * return      Result from the kernel (returned in rax)
 */

// "a"(num)  → RAX = syscall number
// "D"(arg1) → RDI = first argument
// "S"(arg2) → RSI = second argument
// "d"(arg3) → RDX = third argument

unsigned long 
syscall3 (
    unsigned long num, 
    unsigned long arg1, 
    unsigned long arg2, 
    unsigned long arg3 ) 
{
    unsigned long ret=0;

    asm volatile (
        "syscall \n"
        : "=a" (ret)                    // Output: rax contains the return value
        : "a" (num),                    // Input: rax = syscall number
          "D" (arg1),                   // Input: rdi = arg1
          "S" (arg2),                   // Input: rsi = arg2
          "d" (arg3)                    // Input: rdx = arg3
        : "rcx", "r11", "memory"        // Clobbers: syscall changes rcx and r11
    );

    return (unsigned long) ret;
}

// For visual effects
// #todo: We need to implement this kind of worker inside the library
static void on_button_pressed(int button_id)
{
    if (button_id < 0)
        return;

    if (button_id == MyButton_Restart.button_id)
    {
        //libgui_set_ui_component_status(
        //    uic_button_restart,
        //    BS_PRESSED );

        //libgui_redraw_ui_component(
        //    uic_button_restart,
        //    dc00 );

        libgui_on_button_pressed(uic_button_restart, dc00);
    }
    else if (button_id == MyButton_Shutdown.button_id)
    {
        //libgui_set_ui_component_status(
        //    uic_button_shutdown,
        //    BS_PRESSED );

        //libgui_redraw_ui_component(
        //    uic_button_shutdown,
        //    dc00 );

        libgui_on_button_pressed(uic_button_shutdown, dc00);
    }
    else
    {
        // Unknown button
        return;
    }

}

// For visual effects
// #todo: We need to implement this kind of worker inside the library
static void on_button_released(int button_id)
{
    if (button_id < 0)
        return;

    if (button_id == MyButton_Restart.button_id)
    {
        //libgui_set_ui_component_status(
        //    uic_button_restart,
        //    BS_RELEASED );

        //libgui_redraw_ui_component(
        //    uic_button_restart,
        //    dc00 );

        libgui_on_button_released(uic_button_restart, dc00);
    }
    else if (button_id == MyButton_Shutdown.button_id)
    {
        //libgui_set_ui_component_status(
        //    uic_button_shutdown,
        //    BS_RELEASED );

        //libgui_redraw_ui_component(
        //    uic_button_shutdown,
        //    dc00 );

        libgui_on_button_released(uic_button_shutdown, dc00);
    }
    else
    {
        // Unknown button
        return;
    }
}

// Handle click events for components
static void on_button_clicked(int button_id)
{
    if (button_id < 0)
        return;

    switch (button_id)
    {
        case 1:  // MyButton_Restart.icon_id
            // printf("Button %d clicked!\n", button_id);
            rtl_clone_and_execute("reboot.bin");
            // isTimeToQuit = TRUE;  // #test
            gws_time_to_quit(Display);
            // exit(0);
            break;

        case 2:  // MyButton_Shutdown.icon_id
            // printf("Button %d clicked!\n", button_id);
            rtl_clone_and_execute("shutdown.bin");
            //printf("power: Send QUIT message\n");
            //gws_async_command(fd,88,0,0);  // Send quit message
            //isTimeToQuit = TRUE;  // #test
            gws_time_to_quit(Display);
            // exit(0);
            break;

        default:
            printf("Unknown button clicked: %d\n", button_id);
            break;
    };
}


// Hit-test for our fake button in PowerApp
static int __hit_test_button(unsigned long rel_mx, unsigned long rel_my) 
{

// Button Restart
    if ( rel_mx >= MyButton_Restart.left && 
         rel_mx <= MyButton_Restart.left + MyButton_Restart.width &&
         rel_my >= MyButton_Restart.top  && 
         rel_my <= MyButton_Restart.top + MyButton_Restart.height )
    {
        return (int) MyButton_Restart.button_id;
    }

// Button Shutdown
    if ( rel_mx >= MyButton_Shutdown.left && 
         rel_mx <= MyButton_Shutdown.left + MyButton_Shutdown.width &&
         rel_my >= MyButton_Shutdown.top  && 
         rel_my <= MyButton_Shutdown.top + MyButton_Shutdown.height )
    {
        return (int) MyButton_Shutdown.button_id;
    }

    // ...

    return -1;
}

static void update_children(int fd)
{
    struct gws_window_info_d  wi;

    // Get window info
    gws_get_window_info(fd, main_window, &wi);

    unsigned long button_w = wi.cr_width / 4;
    unsigned long button_h = wi.cr_height / 8;

    unsigned long button_y = (wi.cr_height - button_h) / 2;

    unsigned long restart_x  = (wi.cr_width / 4) - (button_w / 2);
    unsigned long shutdown_x = (3 * wi.cr_width / 4) - (button_w / 2);


/*
    // #test It's working
    // But its dangeours.
    // Update the address for the shared flags.
    // printf("sh_flags: %x\n", wi.sh_flags);
    __sh_flags = (unsigned long) wi.sh_flags;
    uint32_t *flags = (uint32_t*) __sh_flags;
    //flags[0] = 1;  // YES
    //flags[0] = 2;  // NOT

    //static int toggle_flag = 0;
    if (toggle_flag == 0) {
        flags[0] = 1;  // YES
        toggle_flag = 1;
    } else {
        flags[0] = 2;  // NO
        toggle_flag = 0;
    }
*/

// #test: We are still thinking about the bits configuration
//#define FLAG_DIRTY  0x0001  // client started drawing
//#define FLAG_READY  0x0002  // client finished drawing
//#define FLAG_ACK    0x0004  // server acknowledged


// -----------------

    if ((void*)dc00 == NULL)
        return;

// The background for the client area
    lingui_draw_rectangle0_dc (
        dc00,
        0, 0, wi.cr_width, wi.cr_height,
        COLOR_WHITE,
        0  // ROP
    );

// Move and redraw buttons

    //if (__paint_is_needed != TRUE)
        //return;

// ------------------------------------------
// String

    libgui_drawstringblock_dc(
        dc00,
        8,
        8,
        COLOR_BLACK,
        "R=Reboot S=Shutdown",
        2
    );

//
// Support for button positions and dimensions
//

// -------------------------------------------------
// Redraw the restart button

    // Relative values
    MyButton_Restart.left = restart_x;
    MyButton_Restart.top  = button_y;

    // Update absolute values.
    MyButton_Restart.absolute_left = 
        wi.left + wi.cr_left + MyButton_Restart.left;
    MyButton_Restart.absolute_top = 
        wi.top + wi.cr_top + MyButton_Restart.top;

    libgui_set_ui_component_position(
        uic_button_restart, 
        MyButton_Restart.left, 
        MyButton_Restart.top );
    libgui_set_ui_component_dimension(
        uic_button_restart,
        button_w,
        button_h );
    libgui_set_ui_component_flags(uic_button_restart, (0x0001 | 0x0002) );
    libgui_redraw_ui_component(uic_button_restart, dc00);

// -------------------------------------------------
// Redraw the shutdown button

    // Relative values
    MyButton_Shutdown.left = shutdown_x;
    MyButton_Shutdown.top  = button_y;

    // Update absolute values
    MyButton_Shutdown.absolute_left = 
        wi.left + wi.cr_left + MyButton_Shutdown.left;
    MyButton_Shutdown.absolute_top = 
        wi.top + wi.cr_top + MyButton_Shutdown.top;

    libgui_set_ui_component_position(
        uic_button_shutdown, 
        MyButton_Shutdown.left, 
        MyButton_Shutdown.top );
    libgui_set_ui_component_dimension(
        uic_button_shutdown,
        button_w,
        button_h );
    libgui_set_ui_component_flags(uic_button_shutdown, (0x0001 | 0x0002) );
    libgui_redraw_ui_component(uic_button_shutdown, dc00);

//
// bmp
//

    if (icon00_cache && icon00_cache->loaded) 
    {
        bmp_decode_bmp_image(
            icon00_cache, dc00, BMP_X, BMP_Y, BMP_SCALE_FACTOR);
    }


//
// eb
//

/*
// #test: Its working fine
    libgui_set_ui_component_position(
        uic_eb, 20, 40 );
    libgui_set_ui_component_dimension(
        uic_eb, 200, 20 );
    libgui_set_ui_component_flags(uic_eb, (0x0001 | 0x0002));
    libgui_redraw_ui_component(uic_eb, dc00);
*/

//
// footer
//

    libgui_set_ui_component_position(
        uic_footer, 0, wi.cr_height - 24 );
    libgui_set_ui_component_dimension(
        uic_footer, wi.cr_width, 24 );
    libgui_set_ui_component_flags(uic_footer, (0x0001 | 0x0002));
    libgui_redraw_ui_component(uic_footer, dc00);
}

static void set_default_responder(int wid)
{
    if (wid >= 0)
        default_responder = wid;
}

static void switch_responder(int fd)
{
/*
    if (default_responder == restart_button) {
        set_default_responder(shutdown_button);
        gws_set_focus(fd, shutdown_button);
    } else {
        set_default_responder(restart_button);
        gws_set_focus(fd, restart_button);
    }
*/
}

static void trigger_default_responder(int fd) 
{
/*
    if (default_responder == restart_button) {
        printf("PowerApp: Enter >> Restart\n");
        rtl_clone_and_execute("reboot.bin");
        exit(0);
    } else if (default_responder == shutdown_button) {
        printf("PowerApp: Enter >> Shutdown\n");
        rtl_clone_and_execute("shutdown.bin");
        exit(0);
    }
*/
}

// ----------------------------------------------------
// Procedure: handles events sent by the display server
// ----------------------------------------------------
static int 
powerProcedure(
    int fd, 
    int event_window, 
    int event_type, 
    unsigned long long1, 
    unsigned long long2 )
{
    int ButtonId = -1;

    if (fd < 0)
        return (int) -1;

    if (event_window < 0)
        return (int) -1;
    if (event_type < 0)
        return (int) -1;

    switch (event_type) {

    // Null event
    case 0:
        return 0;
        break;

    // Redraw child windows
    case MSG_PAINT:
        update_children(fd);
        return 0;
        break;

    case MSG_KEYDOWN:
        switch (long1){

        case VK_RETURN:
            //trigger_default_responder(fd);
            break;

        case 'R':
        case 'r':
            // printf("power: R >> Restart\n");
            
            //on_button_pressed(MyButton_Restart.button_id);  // Visual effect
            libgui_on_button_pressed(uic_button_restart, dc00);

            //rtl_clone_and_execute("reboot.bin");
            // #todo: Close our windows.
            //exit(0);
            break;

        case 'S':
        case 's':
            // printf("power: S >> Shutdown\n");

            //on_button_pressed(MyButton_Shutdown.button_id);  // Visual effect
            libgui_on_button_pressed(uic_button_shutdown, dc00);

            //rtl_clone_and_execute("shutdown.bin");
            //printf("power: Send QUIT message\n");
            //gws_async_command(fd,88,0,0);  // Send quit message
            // #todo: Close our windows.
            //exit(0);
            break;

        // #test: Shut display server down
        case 'Q':
        case 'q':
            // printf("power: Send QUIT message\n");

            // gws_async_command(fd,88,0,0);  // Send quit message
            // #todo: Close our windows.
            //exit(0);
            break;

        };
        break;

    case MSG_KEYUP:
        switch (long1){

        case VK_RETURN:
            //trigger_default_responder(fd);
            break;

        case 'R':
        case 'r':
            printf("power: R >> Restart\n");
            //on_button_released(MyButton_Restart.button_id);  // Visual effect
            libgui_on_button_released(uic_button_restart, dc00);

            rtl_clone_and_execute("reboot.bin");
            //isTimeToQuit = TRUE;  // #test
            gws_time_to_quit(Display);
            // #todo: Close our windows.
            //exit(0);
            break;

        case 'S':
        case 's':
            printf("power: S >> Shutdown\n");
            //on_button_released(MyButton_Shutdown.button_id);  // Visual effect
            libgui_on_button_released(uic_button_shutdown, dc00);
            //rtl_clone_and_execute("shutdown.bin");
            //printf("power: Send QUIT message\n");
            
            gws_async_command(fd, 88, 0, 0);  // Send quit message
            // isTimeToQuit = TRUE;  // #test
            gws_time_to_quit(Display);

            // #todo: Close our windows.
            // exit(0);
            break;

        // Quit the application
        case 'Q':
        case 'q':
            printf("power: Q\n");
            
            // gws_async_command(fd,88,0,0);  // Send quit message
            // isTimeToQuit = TRUE;  // #test
            gws_time_to_quit(Display);
            
            // #todo: Close our windows.
            //exit(0);
            break;

        };
        break;

    case MSG_SYSKEYDOWN:
        switch (long1) {
            case VK_F1:
                printf("PowerApp: VK_F1 >> Restart\n");
                rtl_clone_and_execute("reboot.bin");
                // #todo: Close our windows.
                exit(0);
                return 0;
            case VK_F2:
                printf("PowerApp: VK_F2 >> Shutdown\n");
                //rtl_clone_and_execute("shutdown.bin");
                printf("power: Send QUIT message\n");
                gws_async_command(fd,88,0,0);  // Send quit message
                // #todo: Close our windows.
                exit(0);
                return 0;
            case VK_F11:
                // Should not appear — broker intercepts fullscreen toggle
                printf("PowerApp: VK_F11 (unexpected)\n");
                return 0;

            case VK_ARROW_LEFT: 
            case VK_ARROW_RIGHT: 
                switch_responder(fd); 
                break;

            // reserved for future
            case VK_ARROW_UP: 
            case VK_ARROW_DOWN: 
                printf("PowerApp: Arrow up/down pressed (no action yet)\n"); 
                break;
        };
        break;

    case GWS_MouseClicked:
        //printf("GWS_MouseClicked:\n");
        /*    
        printf("GWS_MouseClicked:\n");
        //printf("MouseClicked event_window = %d\n", event_window);
        // Debug dump of all parameters
        printf("[DEBUG] Event received:\n");
        printf("  fd          = %d\n", fd);
        printf("  event_window= %d\n", event_window);
        printf("  event_type  = %d\n", event_type);
        printf("  long1       = %lu\n", long1);
        printf("  long2       = %lu\n", long2);
        */

        /*
        // Use long1 as the clicked child window ID
        if ((int)long1 == restart_button)
        {
            printf("Restart button clicked\n");
            rtl_clone_and_execute("reboot.bin");
            return 0;
        }
        */

        /*
        if ((int)long1 == shutdown_button)
        {
            printf("Shutdown button clicked\n");
            rtl_clone_and_execute("shutdown.bin");
            return 0;
        }
        */

        //printf("GWS_MouseClicked: done\n");
        break;

    case MSG_MOUSEMOVE:
        //printf("%d %d\n", long1, long2);
        ButtonId = (int) __hit_test_button(long1, long2);

        if (ButtonId <= 0){
            __hover_button_id = -1;
        }
        if (ButtonId > 0){
            __hover_button_id = ButtonId;
        }
        // #we can create a worker called on_mouse_move()
        break;

    case MSG_MOUSEPRESSED:
        //printf("power: MSG_MOUSEPRESSED:\n");
        on_button_pressed(__hover_button_id);  // Visual effect
        break;

    case MSG_MOUSERELEASED:

        //printf("power: Button released: %d\n", __hover_button_id);
        //printf("power: MSG_MOUSERELEASED:\n");

        on_button_released(__hover_button_id);  // Visual effect

        on_button_clicked(__hover_button_id);  // Action

        // #test: Testing the activation
        // We gotta do this only when the window is not active
        //gws_set_active( fd, main_window );
        //gws_refresh_window (fd, main_window);

        break;

    case MSG_CLOSE:

        //gws_destroy_window(fd, restart_button);
        //gws_destroy_window(fd, shutdown_button);
        //gws_destroy_window(fd, main_window);
        //printf("PowerApp: Window closed\n");
        //exit(0);

        //isTimeToQuit = TRUE;  // #test
        gws_time_to_quit(Display);
        break;


    // Unknown event
    default:
        return -1;
        break;
    };

// Fail
    return (int) -1;
}

// ----------------------------------------------------
// Pump: fetches events from the server and dispatches
// ----------------------------------------------------
static void pump(int fd)
{
    struct gws_event_d event;
    event.used = FALSE;
    event.magic = 0;
    event.type = 0;
    //event.long1 = 0;
    //event.long2 = 0;

    struct gws_event_d *e;
    e = (struct gws_event_d *) gws_get_next_event(
        fd, (int) main_window, (struct gws_event_d *) &event );

    if ((void*) e == NULL)
        return;
    if (e->magic != 1234 || e->used != TRUE) 
        return;
    if (e->type <= 0)
        return;

    powerProcedure(fd, e->window, e->type, e->long1, e->long2);
}


int main(int argc, char *argv[])
{
    const char *display_name = "display:name.0";
    int client_fd = -1;

//
// #test
// Generating pageFault (14)
//

// 1. Unmapped address (assuming 0x0 is unmapped)
    // volatile int *ptr = (volatile int *)0x0;
    // int val = *ptr; // Triggers #PF (Read, Not-Present, User -> Error Code 0x4)

// 2. Kernel address (assuming higher-half kernel at 0xFFFF800000000000)
    // volatile int *kptr = (volatile int *)0xFFFF800000000000;
    // *kptr = 42;     // Triggers #PF (Write, Protection Violation, User -> Error Code 0x7)


    // Connect to display server
    Display = gws_open_display(display_name);
    if ((void*) Display == NULL) {
        printf("power_app: Could not open display\n");
        return EXIT_FAILURE;
    }

    client_fd = Display->fd;
    if (client_fd <= 0) {
        printf("power: Invalid fd\n");
        return EXIT_FAILURE;
    }

    //isTimeToQuit = FALSE;
    Display->running = TRUE;

    // Screen size
    unsigned long screen_w = gws_get_system_metrics(1);
    unsigned long screen_h = gws_get_system_metrics(2);

// =========================================
// Library initialization

    int status = -1;
    status = (int) libgui_initialize();
    if (status < 0){
        printf("power_app: on libgui_initialize()\n");
        exit(1);
    }


// =========================================
// #test
// Testing the syscall3 function 

    // #ps
    // #bugbug
    // The syscall is firing and the body of the handler in ring 0 is working, 
    // but its not returning ro the caller here.

    //syscall3(999, 0, 0, 0);  // Invalid syscall number for testing

    //asm ("int $3 \n");

// =========================================
// Main window

    unsigned long mw_style = WS_APP;

    unsigned long win_w = screen_w / 2;
    unsigned long win_h = screen_h / 2;
    unsigned long win_x = screen_w/4;  //(screen_w - win_w) / 2;
    unsigned long win_y = screen_h/4;  //(screen_h - win_h) / 2;

    main_window = 
        (int) gws_create_window(
                client_fd,
                WT_OVERLAPPED,
                WINDOW_STATUS_ACTIVE,  //status
                WINDOW_STATE_NULL,  //state
                "Power Manager",
                win_x, win_y, win_w, win_h,
                0,
                mw_style,  // style
                COLOR_WHITE, COLOR_GRAY );

    if (main_window < 0) {
        printf("power_app: Failed to create main window\n");
        return EXIT_FAILURE;
    }

    //#debug
    //gws_refresh_window(client_fd, main_window);

/*
// =============================
// #test
// Sending to the server the surface shared address.
    //void *sh_add = (void*) malloc(32*1024);  // 32KB
    unsigned long backbuffer_va = (unsigned long) rtl_get_system_metrics(12);
    gws_async_command2(
        client_fd, 
        100, 
        0,
        main_window, backbuffer_va, 0, 0 );
// =============================
*/

// After creating main_window,
// get information about it.
    struct gws_window_info_d wi;
    gws_get_window_info(
        client_fd,
        main_window,
        (struct gws_window_info_d *) &wi );

// ============================================================
// #test
// Update the wproxy structure that belongs to this thread.

    unsigned long m[10];
    int mytid = gettid();
    m[0] = (unsigned long) (mytid & 0xFFFFFFFF);

    // Frame/chrome rectangle
    m[1] = wi.left;
    m[2] = wi.top;
    m[3] = wi.width;
    m[4] = wi.height;

    // Client area rectangle
    // #ps: Relative values
    m[5] = wi.cr_left;
    m[6] = wi.cr_top;
    m[7] = wi.cr_width;
    m[8] = wi.cr_height;

    sc80( 48, &m[0], &m[0], &m[0] );


// ============================================================
// Getting the flag earlier. This way we can use it in the loop.

    __sh_flags = (unsigned long) wi.sh_flags;

// ============================================================
// #test
// Changing the libgui device context
// Create a new one using the values provided by the server.

/*
    // #debug
    printf ("power: dc info address=%x w=%d h=%d bpp=%d\n",
        wi.ca_canvas_base_address,  // ok
        wi.ca_canvas_width,         // ok
        wi.ca_canvas_height,        // fail
        wi.ca_canvas_bpp            // fail
    );
    //while(1){}
*/

// Create a device context structure
// based on the information we got with the server.
// This is a dc to draw into the client area.

    dc00 = (struct dccanvas_d *) libgui_create_dc(
        wi.ca_canvas_base_address,
        wi.ca_canvas_width,
        wi.ca_canvas_height,
        wi.ca_canvas_bpp
    );
    if ((void*)dc00 == NULL){
        printf("power: on dc00\n");
        exit(1);
    }

// bg for the client area
    lingui_draw_rectangle0_dc (
        dc00,
        0, 0, wi.cr_width, wi.cr_height,
        COLOR_WHITE,
        0  // ROP
    );

/*
// Draw horizontal line
    if ((void*)dc00 != NULL)
    {
        libgui_draw_horizontal_line_dc (
            dc00,
            20,  // X1
            30,  // Y
            40,  // X2
            COLOR_GREEN,
            0  // ROP
        );
    }
*/

// String

    libgui_drawstringblock_dc(
        dc00,
        8,
        8,
        COLOR_BLACK,
        "R=Reboot S=Shutdown",
        2
    );

// ============================================================

//
// Support for button positions and dimensions
//

    unsigned long button_w = wi.cr_width / 4;
    unsigned long button_h = wi.cr_height / 8;
    unsigned long button_y = (wi.cr_height - button_h) / 2;

    unsigned long restart_x  = (wi.cr_width / 4) - (button_w / 2);
    unsigned long shutdown_x = (3 * wi.cr_width / 4) - (button_w / 2);

// ============================================================
// Create restart button

    MyButton_Restart.button_id = 1;   // arbitrary ID
    // MyButton_Restart.wid     = main_window; // parent window ID

    // Relative values
    MyButton_Restart.left = restart_x; //4;
    MyButton_Restart.top  = button_y; //4;

    // Absolute coordinates (relative to screen)
    MyButton_Restart.absolute_left = wi.left + wi.cr_left + MyButton_Restart.left;
    MyButton_Restart.absolute_top  = wi.top + wi.cr_top + MyButton_Restart.top;

    // Relative values
    MyButton_Restart.width = button_w;
    MyButton_Restart.height = button_h;

    // Initial state
    // MyButton_Restart.state = 0;

// Create a button
    uic_button_restart = 
        libgui_create_ui_component (
        dc00, 
        UI_COMPONENT_BUTTON,   // type 1 = button 
        MyButton_Restart.left, 
        MyButton_Restart.top, 
        MyButton_Restart.width, 
        MyButton_Restart.height,
        "Restart",
        (0x0001 | 0x0002)
    );
    uic_button_restart->id = 0;  // #ps: Arbitraty for now
    MyButton_Restart.uic_id = uic_button_restart->id;

// ============================================================
// Create shutdown button

    MyButton_Shutdown.button_id = 2;   // arbitrary ID
    // MyButton_Shutdown.wid     = main_window; // parent window ID

    // Relative values
    MyButton_Shutdown.left = shutdown_x;
    MyButton_Shutdown.top  = button_y;

    // Absolute coordinates (relative to screen)
    MyButton_Shutdown.absolute_left = wi.left + wi.cr_left + MyButton_Shutdown.left;
    MyButton_Shutdown.absolute_top  = wi.top + wi.cr_top + MyButton_Shutdown.top;
    MyButton_Shutdown.width         = button_w;
    MyButton_Shutdown.height        = button_h;

    // Initial state
    // MyButton_Shutdown.state = 0;

// Create a button
    uic_button_shutdown = libgui_create_ui_component (
        dc00, 
        UI_COMPONENT_BUTTON,   // type 1 = button 
        MyButton_Shutdown.left, 
        MyButton_Shutdown.top, 
        MyButton_Shutdown.width, 
        MyButton_Shutdown.height,
        "Shutdown",
        (0x0001 | 0x0002)
    );
    uic_button_shutdown->id = 1;  // #ps: Arbitraty for now
    MyButton_Shutdown.uic_id = uic_button_shutdown->id;
// ---------------------

// -----------------------------------------------------
// #test: BMP image

    icon00_cache = (struct bmp_cache_d*) bmp_load_bmp_image(bmp_path);
    if (icon00_cache && icon00_cache->loaded) 
    {
        bmp_decode_bmp_image(
            icon00_cache, dc00, BMP_X, BMP_Y, BMP_SCALE_FACTOR);
    }


//
// Button (Restart)
//

// Now you have:
// wi.cr_left, wi.cr_top, wi.cr_width, wi.cr_height
// which describe the client area rectangle of the main window.

//
// Button (Shutdown)
//

// Set default responder (choose one) 
    //default_responder = restart_button; // Enter will trigger Restart


    //printf("Restart button id = %d\n", restart_button);
    //printf("Shutdown button id = %d\n", shutdown_button);

// ================================================================================

/*
// #test: Its working fine
// Create the editbox (x=20, y=40, 200x20, initial text "hello")
    uic_eb = libgui_create_ui_component(
            dc00,
            UI_COMPONENT_EDITBOX,
            20, 40, 200, 20,
            "hello",
            0 );
    //if (uic_eb == NULL)
        //return -1;
*/

// Create footer component
    uic_footer =
        libgui_create_ui_component(
            dc00,
            UI_COMPONENT_FOOTER,
            0, 
            wi.cr_height -24, 
            wi.cr_width, 
            24,
            "-- footer --", 
            (0x0001 | 0x0002)
        );
    uic_footer->id = 2;  // #ps: Arbitraty for now

// ================================================================================

// Main window: Activate and show.
    gws_set_active( client_fd, main_window );
    //gws_refresh_window(client_fd, main_window);


/*
// ================================
// #test
// Lets setup if we want to block on empty queue or not
// #todo: Create msgctl() api

    int rv = -1;
    rv = (int) sc80( 912, 1000, 1000, 1000 );  // Yes
    //rv = (int) sc80( 912, 1001, 1001, 1001 );  // No
    if (rv < 0){
        printf ("on sc80:912\n");
        exit(0);
    }
*/

    int nSysMsg = 0;

//
// Event loop
//

// #ps:
// The purpose of this loop is only get system events,
// not to get events from the display server.
// Will will try this way for performance reasons.

    while (1){

        // if (isTimeToQuit == TRUE)
            // break;

        if(Display->running != TRUE)
            break;

        // #test It's working
        // But its dangeours.
        // Get value inside the shared area

        //char *p;
        if (__sh_flags != 0)
        {
            char *flags_ptr = (char *) __sh_flags;
            if (*flags_ptr & 0x0008)
            {
                // Clear BLIT bit
                *flags_ptr &= ~0x0008;
                // Redraw
                update_children(client_fd);
            }
            //if (*p == 1)
            //{
            //    printf("power: FLAGS\n");
            //    exit(0);
            //}
        }

        // 1. Pump events from Display Server
        // #bugbug:
        // This pump is very slow, affecting the responsivity
        // for the other pump that gets events from the system.
        
        // pump(client_fd);

        // 2. Pump events from Input Broker (system events)
        //for (nSysMsg=0; nSysMsg<32; nSysMsg++){
        if (rtl_get_event() == TRUE)
        {
            // IN: wid, event type, VK, scancode.
            powerProcedure(
                client_fd,
                (int) RTLEventBuffer[0],
                (int) RTLEventBuffer[1],
                (unsigned long) RTLEventBuffer[2],
                (unsigned long) RTLEventBuffer[3] );
            RTLEventBuffer[1] = 0;  // Clear after dispatch
        }
        // };
    };

    //if (isTimeToQuit == TRUE)
    if (Display->running != TRUE)
    {
        printf("PowerApp: Close window\n");
        gws_destroy_window(client_fd, main_window);
    }

    if (client_fd > 0)
        close(client_fd);

    // printf("power: Send QUIT message\n");
    // Send quit message. It quits the server.
    // gws_async_command(fd,88,0,0);

    return EXIT_SUCCESS;
}

// tty.h
// Kernsl-side support for TTYs.
// Created by Fred Nora.

#ifndef __TTY_TTY_H
#define __TTY_TTY_H  1

#define TTY_MAGIC  1234
#define TTY_BUF_SIZE  1024

#define TTYCHARS_COUNT_MAX  25    //80 
#define TTYLINES_COUNT_MAX  25    //25 

// driver types
//TTY_DRIVER_TYPE_SYSTEM
//TTY_DRIVER_TYPE_CONSOLE
//TTY_DRIVER_TYPE_SERIAL
//TTY_DRIVER_TYPE_PTY

// type
#define TTY_TYPE_UNDEFINED  0
#define TTY_TYPE_CONSOLE    1000  // Kernel console
#define TTY_TYPE_PTY        2000  // Virtual terminal
#define TTY_TYPE_SERIAL     3000  // Serial port
// ...

// subtype
#define TTY_SUBTYPE_UNDEFINED  0
#define TTY_SUBTYPE_CONSOLE_MASTER  100
#define TTY_SUBTYPE_CONSOLE_SLAVE   200
#define TTY_SUBTYPE_PTY_MASTER      300
#define TTY_SUBTYPE_PTY_SLAVE       400
// ...

// These bits are used in the flags field of the tty structure.
#define TTY_THROTTLED         0	/* Call unthrottle() at threshold min */
#define TTY_IO_ERROR          1	/* Cause an I/O error (may be no ldisc too) */
#define TTY_OTHER_CLOSED      2	/* Other side (if any) has closed */
#define TTY_EXCLUSIVE         3	/* Exclusive open mode */
#define TTY_DEBUG             4	/* Debugging */
#define TTY_DO_WRITE_WAKEUP   5	/* Call write_wakeup after queuing new */
#define TTY_PUSH              6	/* n_tty private */
#define TTY_CLOSING           7	/* ->close() in progress */
#define TTY_LDISC             9	/* Line discipline attached */
#define TTY_LDISC_CHANGING   10	/* Line discipline changing */
#define TTY_LDISC_OPEN       11	/* Line discipline is open */
#define TTY_HW_COOK_OUT      14	/* Hardware can do output cooking */
#define TTY_HW_COOK_IN       15	/* Hardware can do input cooking */
#define TTY_PTY_LOCK         16	/* pty private */
#define TTY_NO_WRITE_SPLIT   17	/* Preserve write boundaries to driver */
#define TTY_HUPPED           18	/* Post driver->hangup() */
#define TTY_FLUSHING         19	/* Flushing to ldisc in progress */
#define TTY_FLUSHPENDING     20	/* Queued buffer flush pending */


//
// Console modes
//

// Shift + Fn handling
// The session manager decides what the hotkeys switch to. ex:
// F1 -> Console 0
// F2 -> Console 1
// F3 -> Console 2
// F4 -> Console 3 (gui session)


// The prefix KD_ explicitly stands for Keyboard and Display.

// This is the standard mode for a text console. 
// In this mode, the kernel's terminal emulator handles character output, 
// draws glyphs onto the screen, and manages the cursor.
#define KD_TEXT  1000

// In this mode, an application 
// (such as an X server or a program using a framebuffer) 
// takes direct control of the display hardware (the framebuffer). 
// The kernel's standard text drawing and cursor management are disabled. 
// Direct Control: 
// The application has pixel-level control over the display, 
// bypassing the kernel's text-mode rendering.
// Ignored Writes: 
// Standard write() system calls to the virtual terminal 
// are ignored in this mode; 
// output must be handled by the application 
// directly manipulating the display memory.

#define KD_GRAPHICS  2000 

// For tty_ioctl
#define KDSETMODE   8000


// Chars
// Some special chars from termios
// used in the tty.

#define START_CHAR(tty)  ((tty)->termios.c_cc[VSTART])
#define STOP_CHAR(tty)   ((tty)->termios.c_cc[VSTOP])
#define EOF_CHAR(tty)    ((tty)->termios.c_cc[VEOF])
#define INTR_CHAR(tty)   ((tty)->termios.c_cc[VINTR])
#define ERASE_CHAR(tty)  ((tty)->termios.c_cc[VERASE])

// Flags
// Some flags from termios
// used in the tty.

#define _L_FLAG(tty,f)  ((tty)->termios.c_lflag & f)
#define _I_FLAG(tty,f)  ((tty)->termios.c_iflag & f)
#define _O_FLAG(tty,f)  ((tty)->termios.c_oflag & f)

#define L_CANON(tty)    _L_FLAG((tty),ICANON)
#define L_ISIG(tty)     _L_FLAG((tty),ISIG)
#define L_ECHO(tty)     _L_FLAG((tty),ECHO)
#define L_ECHOE(tty)    _L_FLAG((tty),ECHOE)
#define L_ECHOK(tty)    _L_FLAG((tty),ECHOK)
#define L_ECHOCTL(tty)  _L_FLAG((tty),ECHOCTL)
#define L_ECHOKE(tty)   _L_FLAG((tty),ECHOKE)

#define I_UCLC(tty)  _I_FLAG((tty),IUCLC)
#define I_NLCR(tty)  _I_FLAG((tty),INLCR)
#define I_CRNL(tty)  _I_FLAG((tty),ICRNL)
#define I_NOCR(tty)  _I_FLAG((tty),IGNCR)

#define O_POST(tty)   _O_FLAG((tty),OPOST)
#define O_NLCR(tty)   _O_FLAG((tty),ONLCR)
#define O_CRNL(tty)   _O_FLAG((tty),OCRNL)
#define O_NLRET(tty)  _O_FLAG((tty),ONLRET)
#define O_LCUC(tty)   _O_FLAG((tty),OLCUC)

//
// Modes
//

// This TTY is using the associated file to transfer data.
#define TTY_OPERATION_MODE_USING_FILE  1000
// This TTY is using the associated file to transfer data.
#define TTY_OPERATION_MODE_USING_QUEUE  2000
// ..

//
// Queue operation modes
//

// Canonical Mode (Cooked Mode): 
//     Line by line.
#define TTYQUEUE_OPERATION_MODE_CANOCICAL  100
// Raw Mode: 
//     the raw byt. scancode.
#define TTYQUEUE_OPERATION_MODE_RAW  200
// Cbreak Mode (Character-by-Character Mode): 
//     Char by char. After processing the scancode.
#define TTYQUEUE_OPERATION_MODE_CHAR  300
// Silent Mode:
//     Do not display the output.
#define TTYQUEUE_OPERATION_MODE_SILENT  400


/*
struct ttybuffer_d
{
    int used;
    int magic;
// #importante:
// Usaremos um stream sem  nome para gerenciar a 
// área de memória que a tty precisa como buffer.
    file *stream;
    struct ttybuffer_d *next;
};
struct ttybuffer_d *CurrentTTYBUFFER;
*/


struct tty_line_d
{
    //int index;
    char CHARS[80];
    char ATTRIBUTES[80];  //Isso poderia ser unsigned long.	
// Início e fim da string dentro da linha. O resto é espaço.
    int left;
    int right;
//Posição do cursor dentro da linha.
    int pos;
};


// Where the bytes are stored.
struct tty_queue 
{
// Save the bytes here.
    char buf[TTY_BUF_SIZE];
    int buffer_size;

// Quantidade de bytes dentro do buffer.
// Se colocar mais isso aumenta, se retirarmos, isso diminui.
    int cnt;

// Offsets
    unsigned long head;  // In
    unsigned long tail;  // Out

// Contador de line feed.
    //int lf_counter;

// Vamos acordar as threads que estão nessa lista.
// Eh uma lista encadeada de 
// threads esperando nessa fila.
    struct thread_d *thread_list;
};

//
// TTY session types
//

// Text-mode interactive session.
// Traditional text console session.
// The tty is rendered directly by the kernel console renderer.
#define TTY_SESSION_TYPE_CONSOLE   1000

// Graphical interactive session.
// Graphical desktop session.
// The display server owns the display device and framebuffer.
#define TTY_SESSION_TYPE_GUI       2000

// Remote interactive session.
// Remote terminal session.
// Input/output is redirected through a network connection.
#define TTY_SESSION_TYPE_REMOTE    3000

// Diagnostic and kernel-debug session.
// Debugging session.
// Used for kernel diagnostics, serial consoles, and debug output.
// #ps: We can redirect to the serial port for example.
#define TTY_SESSION_TYPE_DEBUG     4000

// Non-interactive session without a local display.
// Headless session.
// No local display device is available; output is redirected elsewhere.
#define TTY_SESSION_TYPE_HEADLESS  5000

struct tty_session_d 
{
    int type;
    // ...

    // #todo:
    // User information, like user session structure.
    // #ps: We already have information related with the user.
    // We only need to connect those information with this one.
};

// Selects the worker given the destination 
// when writing into the tty's output queue.
// see: int output_worker_number;
#define TTY_OUTPUT_WORKER_FGCONSOLE   0
#define TTY_OUTPUT_WORKER_STDIN       1
#define TTY_OUTPUT_WORKER_SERIALPORT  2
#define TTY_OUTPUT_WORKER_PTYSLAVE    3
// ...

#define TTY_NAME_SIZE  64
#define CHARSET_NAME_SIZE  64

// tty_d:
// The data structure for virtual TTY devices.
// This is used by the ring 0 kernel consoles and 
// for the ring 3 virtual terminals.

struct tty_d
{
    struct kobject_d kobj;
    int used;
    int magic;
    int index;  // The ID for the TTY structure

    struct tty_session_d  session;

// File pointer:
// To setup the device.
// If we're using the raw mode with redirection, 
// we can send data directly to the file, avoiding the queues.
    file *fp;

// Name support
    char name[TTY_NAME_SIZE];
    size_t Name_len;

// type of tty
//#define TTY_TYPE_CONSOLE    1000 (Kernel Console)
//#define TTY_TYPE_PTY        2000 (Virtual terminal)
//#define TTY_TYPE_SERIAL     3000 
// ...
    short type;

// subtype of tty
//#define TTY_SUBTYPE_PTY_MASTER   100
//#define TTY_SUBTYPE_PTY_SLAVE    200
// ...
    short subtype;

// TTY mode.
    //unsigned short tty_mode;

// Ownership
// In the case of a virtual terminal,
// this is the thread that is able to read this file.
    tid_t __owner_tid;

    int initialized;

// The TTY is blocked by the system,
// and we can't read or write on it.
// The TTY can't receive or send data.
// If a process try to write in a blocked TTY it will be blocked.
    int is_blocked;

//
// == Security ============================================
//

// What is the user logged in this terminal?
// see: user.h
    struct user_info_d *user_info;
    struct usession_d  *user_session;
// cgroup
    struct cgroup_d  *cgroup;
// ===================================================

//
// == Storage ========
//

// The buffer. The box.

//
// Buffers.
//

// If the buffer are used or not.
// options: TRUE, FALSE.
    int nobuffers;

// Canonical. (cooked mode)
// Applications programs reading from the terminal 
// receive entire lines, after line editing has been 
// completed by the user pressing return.


//:: Input queues
    struct tty_queue raw_queue;        // Raw input buffer. (Raw keystrokes)
    struct tty_queue canonical_queue;  // Canonical buffer. (Fully processed lines)

//:: Output queue
    struct tty_queue output_queue;     // Output buffer. (Bytes to display)


// What worker this tty wants to use 
// when writing into output queue.
    int output_worker_number;

// Saving prev char into the struct
// to avoid conflict when multiple threads are calling the same worker.
    char prev_char;

//
// == Synchronization ========
//

// Flag para sincronizaçao de leitura e escrita de eventos.
    int new_event;

// Synch and job control.
// This way the TTY driver can send the input to the forground process.


//
// == Device info ==================
//

// Device.
    //struct device_d *device;
    struct ttydrv_d *driver;

// i don't like this
// line discipline
// (Virtual functions).
    struct ttyldisc_d *ldisc;

//
// ==  properties ========================
//

    unsigned long flags;  // TTY flags

// TTY's operation mode.
    int operation_mode;

// TTY QUEUE's operation mode.
    int queue_operation_mode;

//
// == Actions ==============
//

// This tty is actually a pty.
// It means some ring 3 virtual terminal is using it.
// Let's register its PID or even TID here.

    pid_t virtual_terminal_pid;
    //tid_t virtual_terminal_tid;

//
// #test
// Private backbuffer. Each tty can have its own backbuffer.
// For now all the ttys are usign the same backbuffer address.
//

    // unsigned long backbuffer_address;
    // size_t backbuffer_size_in_bytes;

//------------------------------
// The winsize structure used in ioctl().
// see: kioctl.h
    struct winsize_d  winsize;

//------------------------------
// see: ktermios.h
    struct termios_d  termios;

//
// Echo support
//

    // Maybe we can create a structure for echo support. 
    // tty->Echo.cursor_x;

//
// Cursor support.
//

// Cursor position in bytes.
    unsigned long cursor_x;
    unsigned long cursor_y;
// Margins in bytes.
// The cursor respect these limits.
    unsigned long cursor_left;    // Left margin. In chars.
    unsigned long cursor_top;     // Top margin. In lines.
    unsigned long cursor_right;   // Right margin. In chars.
    unsigned long cursor_bottom;  // Bottom margin. In lines.
// Cursor dimentions in pixel.
    unsigned long cursor_width_in_pixels;
    unsigned long cursor_height_in_pixels;

//--------------------------------

// Charset support.
// See: kbdmap.c, kbdmap.h
// #todo
// Maybe we can create a structure for that.
// see:
// https://man7.org/linux/man-pages/man7/charsets.7.html

    int charset_id;  // What charset we are using at this moment

// Language id.
// x = 'en-br'
// English BR for abnt2.
    int charset_lang_id;

    void *charset_lowercase;    // Lowercase
    void *charset_uppercase;    // Uppercase (Shift + key)
    void *charset_controlcase;  // (control + key)
    size_t charset_size;

// Charset name
    char charset_name[CHARSET_NAME_SIZE];
    size_t charset_name_size;

// Foreground and background colors for chars
    uint32_t fg_color;
    uint32_t bg_color;

// Default colors for SGR reset ( ESC[m )
    uint32_t default_fg_color;
    uint32_t default_bg_color;

// Font support
// see: font.c, char.c
    void *font_address;

// Is it a fullscreen console?
    int fullscreen_flag;

// Redirection:
// Master/slave relashionship
    struct tty_d *link;
    int is_linked;

// Navigation
    struct tty_d  *next;
};

//
// == prototypes ===============================================
//

//
// Flush
//

void tty_flush_raw_queue(struct tty_d *tty, int console_number);
void tty_flush_canonical_queue(struct tty_d *tty, int console_number);
void tty_flush_output_queue(struct tty_d *tty, int console_number);

void 
tty_flush_output_queue_to_serial(
    struct tty_d *tty, 
    int port_number );
void tty_flush_output_queue_to_stdin( struct tty_d *tty);

void tty_flush_output_queue_ex(struct tty_d *tty);

void tty_flush0(struct tty_d *tty,int console_number);
void tty_flush(struct tty_d *tty);

int 
tty_copy_raw_buffer( 
    struct tty_d *tty_to, 
    struct tty_d *tty_from );

int 
tty_copy_output_buffer( 
    struct tty_d *tty_to, 
    struct tty_d *tty_from );

int tty_queue_putchar(struct tty_queue *q, char c);
int tty_queue_getchar(struct tty_queue *q);


/*
// Write into the raw queue.
int 
__tty_write_old ( 
    struct tty_d *tty, 
    char *buffer, 
    int nr );
*/

ssize_t __tty_read(struct tty_d *tty, char *buf, size_t size);
ssize_t __tty_write(struct tty_d *tty, const char *buf, size_t size);


int __tty_read2(struct tty_d *tty, char *buffer, int nr);
// Write into the output queue.
int __tty_write2(struct tty_d *tty, char *buffer, int nr);



int __tty_read3(struct tty_d *tty, char *buffer, int nr);
int __tty_write3(struct tty_d *tty, char *buffer, int nr);


int __tty_read_mode(struct tty_d *tty, char *buffer, int nr, int mode);
int __tty_write_mode(struct tty_d *tty, char *buffer, int nr, int mode);


int 
tty_read ( 
    int fd, 
    char *buffer, 
    int n );

int 
tty_write ( 
    int fd, 
    char *buffer, 
    int n );



int 
sys_tty_read ( 
    int fd, 
    char *buffer, 
    int n );

int 
sys_tty_write ( 
    int fd, 
    char *buffer, 
    int n );

int tty_set_output_worker(struct tty_d *tty, int worker_number);

int tty_reset_termios (struct tty_d *tty);

struct tty_d *file_tty(file *f);
int tty_delete (struct tty_d *tty);

void tty_start (struct tty_d *tty);
void tty_stop (struct tty_d *tty);

int 
tty_gets ( 
    struct tty_d *tty, 
    struct termios_d *termiosp );

int 
tty_sets ( 
    struct tty_d *tty, 
    int options, 
    struct termios_d *termiosp );

int 
tty_ioctl ( 
    int fd, 
    unsigned long request, 
    unsigned long arg );

//
// $
// CREATE
//

struct tty_d *tty_create(short type, short subtype, const char *devname);

#endif    


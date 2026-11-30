// gws.c
// The main file for the client-side library.
// It sends requests to the display server
// following the gramado network protocol.
// Created by Fred Nora.

// rtl
#include <types.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <heap.h>
#include <sys/socket.h>
#include <rtl/gramado.h>

#include <arpa/inet.h>

// libgws
#include "include/gws.h"

// Library version support.
// See: gws.h
struct libgws_version_d  libgwsVersion;
// The current display
struct gws_display_d *libgws_disp;
// Event
struct gws_event_d *CurrentEvent;
// Strings
const char *title_when_no_title = "Window";
// Shared
char __string_buffer[512];   // dst

// #test
// Tentando deixar o buffer aqui e aproveitar em mais funções.
// #??
// Podemos ter um buffer de request dentro da estrutura de display.
// Isso é melhor que um buffer global solto,
// Dessa forma cada display pode ter seus próprios buffers.
// #todo:
// Talvez um socket deva ter pelo menos o tamanho de um pacote de rede.
// Para assim enviarmos pacotes de rede usando a infraestrutura de socket.
// Mas por enquanto estamos usando a infraestrutura de sockets
// para transportamos mensagens de 512 bytes, contendo o protocolo
// desse sistema de janelas.

//
// == prototyes (internals) =========================
//

// == Draw Char ==========================
// No response
static int 
__gws_drawchar_request (
    int fd,
    int window_id,
    unsigned long left,
    unsigned long top,
    unsigned int color,
    unsigned int ch );


// == Draw text ==========================
// No response
static int 
__gws_drawtext_request (
    int fd,
    int window_id,
    unsigned long left,
    unsigned long top,
    unsigned int color,
    const char *string );


// == Set text ==========================
// No response
static int 
__gws_settext_request (
    int fd,
    int window_id,
    unsigned long left,
    unsigned long top,
    unsigned long color,
    char *string );


// == Get text ==========================
static int 
__gws_gettext_request (
    int fd,
    int window_id,
    unsigned long left,
    unsigned long top,
    unsigned long color,
    char *string );
static char *__gws_gettext_response(int fd);


// == Clone and execute ==========================
static int 
__gws_clone_and_execute_request (
    int fd,
    unsigned long arg1,
    unsigned long arg2,
    unsigned long arg3,
    unsigned long arg4,
    const char *string );
static int __gws_clone_and_execute_response(int fd);

// == Change window position ==================
static int 
__gws_change_window_position_request ( 
    int fd, int window, unsigned long x, unsigned long y );
static int __gws_change_window_position_reponse(int fd);


// == Resize window ==========================
static int 
__gws_resize_window_request ( 
    int fd, int window, unsigned long w, unsigned long h );
static int __gws_resize_window_reponse(int fd);


// == Redraw window ==========================
// No response
static int 
__gws_redraw_window_request( int fd, int window, unsigned long flags );


// == Get next event ==========================
static int __gws_get_next_event_request(int fd,int wid);
static struct gws_event_d *__gws_get_next_event_response ( 
    int fd, 
    struct gws_event_d *event );

// == Get window info ==========================
static int __gws_get_window_info_request(int fd, int wid);
static struct gws_window_info_d *__gws_get_window_info_response(
    int fd,
    struct gws_window_info_d *window_info );

// == Refresh Window ==========================
// No response
static int __gws_refresh_window_request(int fd, int window);


// == Create Window ==========================
static int 
__gws_createwindow_request (
    int fd,
    unsigned long left,
    unsigned long top,
    unsigned long width,
    unsigned long height,
    unsigned int bg_color,
    unsigned long type,
    unsigned long status,
    unsigned long state,
    unsigned long style,
    unsigned long parent,
    const char *name );
static wid_t __gws_createwindow_response(int fd);


// == refresh rectangle ====================
static int 
__gws_refresh_rectangle_request (
    int fd,
    unsigned long left,
    unsigned long top,
    unsigned long width,
    unsigned long height );
static int __gws_refresh_rectangle_response(int fd);


// == draw rectangle ====================
static int 
__gws_draw_rectangle_request (
    int fd,
    int wid,
    unsigned long left,
    unsigned long top,
    unsigned long width,
    unsigned long height,
    unsigned int color,
    int fill,
    unsigned long rop );
static int __gws_draw_rectangle_response(int fd);


// worker: Clear message buffer
static void __gws_clear_msg_buff(void);

//
// == Helper functions ============================
//

static void __gws_clear_msg_buff(void)
{
    register int i=0;

    if ((void*) libgws_disp == NULL)
        return;
    if (libgws_disp->magic != 1234)
        return;

    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };
}

static int 
__gws_drawchar_request (
    int fd,
    int window_id,
    unsigned long left,
    unsigned long top,
    unsigned int color,
    unsigned int ch )
{
    int n_writes = 0;

// Parameters:
    if (fd<0){
        goto fail;
    }
    // #todo? wid

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// 0, msg code, 0, 0
    message_buffer[0] = (unsigned long) 0;
    message_buffer[1] = (unsigned long) GWS_DrawChar;
    message_buffer[2] = (unsigned long) 0;
    message_buffer[3] = (unsigned long) 0;
// wid, l, t, color.
    message_buffer[4] = (unsigned long) window_id;
    message_buffer[5] = (unsigned long) (left  & 0xFFFF); 
    message_buffer[6] = (unsigned long) (top   & 0xFFFF); 
    message_buffer[7] = (unsigned long) (color & 0xFFFFFFFF); 
// The 'char'.
    message_buffer[8] = (unsigned long) (ch & 0xFF);
    //message_buffer[0] = (unsigned long) 0;
    // ...

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;
fail:
    return (int) -1;
}

// Draw text
static int 
__gws_drawtext_request (
    int fd,
    int window_id,
    unsigned long left,
    unsigned long top,
    unsigned int color,
    const char *string )
{
    register int i=0;
    int n_writes = 0;
    char LocalString[256];

// Parameters:
    if (fd<0){
        goto fail;
    }
    // #todo: wid
// String validation
    if ((void*) string == NULL)
        goto fail;
    if (*string == 0)
        goto fail;

// String size
    size_t StringSize = 0;
    StringSize = (size_t) strlen(string);
    if (StringSize <= 0)
        goto fail;
    if (StringSize > 256)
        goto fail;

    memset(LocalString, 0, 256);
    sprintf(LocalString,string);
    // #todo #bugbug
    // That’s not safe — sprintf expects a format string. It should be:
    //snprintf(LocalString, sizeof(LocalString), "%s", string);
    // Otherwise, if string contains % characters, it will misbehave.

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Clean the main buffer
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// 0, msg code, 0, 0
    message_buffer[0] = 0;
    message_buffer[1] = GWS_DrawText;
    message_buffer[2] = 0;
    message_buffer[3] = 0;
// wid, l, t, color
    message_buffer[4] = window_id;
    message_buffer[5] = left;
    message_buffer[6] = top;
    message_buffer[7] = (unsigned long) (color & 0xFFFFFFFF);

// String support
// Fill the string buffer
    const int StringOffset = 8;
    char *target_base = (char *) &message_buffer[StringOffset];
    // Clean the target buffer.
    memset(target_base, 0, 256);
    if (StringSize > 256)
        goto fail;
    // Copy the string, given it's size.
    for (i=0; i<StringSize; i++)
    {
        //*target_base = *string;   // Put a char.
        // Increment both
        //target_base++;
        //string++; 
        *target_base = LocalString[i];
        target_base++;
    };
    // Finalize the string
    *target_base = 0;

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;

fail:
    return (int) -1;
}

// request: set text
static int 
__gws_settext_request (
    int fd,
    int window_id,
    unsigned long left,
    unsigned long top,
    unsigned long color,
    char *string )
{
    register int i=0;
    int n_writes = 0;

// Parameters:
    if (fd<0){
        goto fail;
    }
    // #todo: wid
    if ((void*) string == NULL)
        goto fail;
    if (*string == 0)
        goto fail;


    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// 0, msg code, 0, 0.
    message_buffer[0] = 0;
    message_buffer[1] = GWS_SetText;
    message_buffer[2] = 0;
    message_buffer[3] = 0;
// wid, l, t, color.
    message_buffer[4] = window_id;
    message_buffer[5] = left; 
    message_buffer[6] = top; 
    message_buffer[7] = color;

// String support
// Fill the string buffer
    static int string_off = 8;
    char *p = (char *) &message_buffer[string_off];

    // 250 is the max limit for now.
    // #bugbug: Too smal for multiple lines.
    // #bugbug: What is the string size?

    size_t StringLenght = 0;
    StringLenght = (size_t) strlen(string);
    if (StringLenght <= 0){
        printf("__gws_settext_request: StringLenght\n");
        exit(0);
    }
    if (StringLenght > 250)
        StringLenght = 250;

    for (i=0; i<StringLenght; i++)
    {
        *p = *string;    // Put a char
        p++;             // Increment target pointer
        string++;        // Increment source pointer 
    };

    *p = 0;  // Finalize the string

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;

fail:
    return (int) -1;
}

// request: get text
static int 
__gws_gettext_request (
    int fd,
    int window_id,
    unsigned long left,
    unsigned long top,
    unsigned long color,
    char *string )
{
    int n_writes = 0;

// Parameters:
    if (fd<0){
        goto fail;
    }
    // #todo: wid
    if ((void*) string == NULL)
        goto fail;
    if (*string == 0)
        goto fail;

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// 0, msgcode, 0, 0
    message_buffer[0] = 0;
    message_buffer[1] = GWS_GetText;
    message_buffer[2] = 0;
    message_buffer[3] = 0;
// wid, l, t, color
    message_buffer[4] = window_id;
    message_buffer[5] = left; 
    message_buffer[6] = top; 
    message_buffer[7] = color;

/*
// String support
// Fill the string buffer
    register int i=0;
    int string_off=8;
    char *p = (char *) &message_buffer[string_off];
    for (i=0; i<250; i++)
    {
        *p = *string;   // Put a char.
        // Increment both
        p++;
        string++; 
    };
    *p = 0;  // finalize the string
*/

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;

fail:
    return (int) -1;
}

// response: get text
// Waiting for response.
// Espera para ler a resposta. 
// Esperando com yield como teste.
// Isso demora, pois a resposta só será enviada depois de
// prestado o servido.
// obs: Nesse momento deveríamos estar dormindo.
// #todo
// Podemos checar antes se o fd 
// representa um objeto que permite leitura.
// Pode nem ser possível.
// Mas como sabemos que é um soquete,
// então sabemos que é possível ler.

static char *__gws_gettext_response(int fd)
{
    register int i=0;
    ssize_t n_reads=0;

    if (fd<0){
        //printf ("__gws_gettext_response: fd\n");
        return NULL;  
    }

    if ((void*) libgws_disp == NULL)
        return NULL;
    if (libgws_disp->magic != 1234)
        return NULL;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;
    char *p = (char *) &message_buffer[8];  // src

// #caution
// Waiting for response.
// We can stay here for ever.

response_loop:

    n_reads = 
        (ssize_t) recv(
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );

    //if (n_reads<=0){
    //    goto response_loop;
    //}
    
    // #bugbug: Loop infinito.
    // Se retornou 0, podemos tentar novamente.
    if (n_reads == 0){
        goto response_loop;
    }
    
    // Se retornou -1 é porque algo está errado com o arquivo.
    if (n_reads < 0)
    {
        gws_debug_print ("__gws_gettext_response: recv fail.\n");
        printf          ("__gws_gettext_response: recv fail.\n");
        printf ("Something is wrong with the socket.\n");
        return NULL;
    }

// Get the message sent by the server.
    int msg = (int) message_buffer[1];   
    switch (msg){
        case SERVER_PACKET_TYPE_REPLY:
            goto process_reply;
            break;
        //case SERVER_PACKET_TYPE_REQUEST:
        //case SERVER_PACKET_TYPE_EVENT:            
        //case SERVER_PACKET_TYPE_ERROR:
        default:
            //printf ("__gws_gettext_response: Not a reply\n");
            return NULL;
            break; 
    };

// Process reply
// A resposta tras o window id no início do buffer. 
process_reply:

    // #test
    //gws_debug_print ("terminal: Testing close() ...\n"); 
    //close (fd);

    //gws_debug_print ("terminal: bye\n"); 
    //printf ("terminal: Window ID %d \n", message_buffer[0] );
    //printf ("__gws_gettext_response: process_reply\n");

    // #todo
    // Podemos usar a biblioteca e testarmos
    // vários serviços da biblioteca nesse momento.
    memset(__string_buffer, 0 ,512);
// Get from message buffer
// and put it into the local buffer.
    for (i=0; i<256; i++)
    {
        __string_buffer[i] = *p; 
        p++;
    };
    __string_buffer[i+1] = 0; // finalize the local buffer.

   //printf ("__gws_gettext_response: __string_buffer[] %s\n",__string_buffer);
   //while(1){}

// Return the address of a local buffer.
    return (char*) __string_buffer;
}

// == get window info request ==========================
// Let's get some information about the given window.
// Send request:
// Setup the parameters and
// write the data into the file.
static int __gws_get_window_info_request(int fd, int wid)
{
    int n_writes = 0;

    //gws_debug_print ("__gws_get_window_info_request: wr\n");

// Parameters:
    if (fd < 0){
        goto fail;
    }
    if (wid < 0){
        goto fail;
    }

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet; 

// Window ID, msg code, libgws signatures
    message_buffer[0] = wid;
    message_buffer[1] = GWS_GetWindowInfo;
    message_buffer[2] = (unsigned long) 1234;
    message_buffer[3] = (unsigned long) 5678;
    //...

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes; 

fail:
    return (int) -1;
}

// get window info response ===================
// #importante
// As informações devem ficar aqui até que o cliente pegue.
// Um ponteiro será devolvido para ele.
static struct gws_window_info_d *__gws_get_window_info_response(
    int fd,
    struct gws_window_info_d *window_info )
{
    ssize_t n_reads=0;
// The header.
    int wid=0;
    int msg_code=0;
    int sig1=0;
    int sig2=0;
    register int i=0;

// Parameters:
    if (fd < 0){
        return NULL;
    }
    if ((void*) window_info == NULL){
        return NULL;
    }

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    // Size: 512 chars
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Fail it. (Invalidate)
    window_info->used = FALSE;
    window_info->magic = 0;

// Clear the local buffer and populate it with the incoming data
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };
// Read
    n_reads = 
        (ssize_t) recv ( 
                    fd, 
                    libgws_disp->packet, 
                    sizeof(libgws_disp->packet), 
                    0 );
    if (n_reads <= 0){
        return (struct gws_window_info_d *) window_info;
    }

// We are waiting for a reply. Otherwise it fails.

    int msg = (int) message_buffer[1];
    msg = (msg & 0xFFFFFFFF);

    switch (msg){
    case SERVER_PACKET_TYPE_REPLY:
        goto process_response;
        break;
    //case SERVER_PACKET_TYPE_EVENT:
    //case SERVER_PACKET_TYPE_REQUEST:
    //case SERVER_PACKET_TYPE_ERROR:
    default:
        goto fail;
        break; 
    };

// Put the message info into the structure.
process_response:

// ------------------------------------
// Get the header.
// Window ID, msg code, signature 1234, signature 5678.
    wid      = (int)           message_buffer[0];
    msg_code = (int)           message_buffer[1];  // Event: It's a reply.
    sig1     = (unsigned long) message_buffer[2];
    sig2     = (unsigned long) message_buffer[3];

// Signature fails
    if (sig1 != 1234){ goto fail; }
    if (sig2 != 5678){ goto fail; }

    if (msg_code != SERVER_PACKET_TYPE_REPLY)
        goto fail;

    //printf("__gws_get_next_event_response: WE GOT THE DATA\n");

// ---------------------------------------
// If it's a reply. 
// Get the data field and populate the window info structure.
// IsReply:
    
// ------------------------------------
 
    //window_info->wid   = (int) message_buffer[4];  // wid
    //window_info->pwid  = (int) message_buffer[5];  // parent wid
    //window_info->type  = (int) message_buffer[6];  // window type

// ------------------------------------
// Extra fields 1
// Window frame: l,t,w,h
    window_info->left   = (unsigned long) message_buffer[4];  // left 
    window_info->top    = (unsigned long) message_buffer[5];  // top
    window_info->width  = (unsigned long) message_buffer[6];  // width
    window_info->height = (unsigned long) message_buffer[7];  // height

    //#debug
    //printf("libgws-side: l=%d t=%d w=%d h=%d\n",
    //    window_info->left, 
    //    window_info->top, 
    //    window_info->width, 
    //    window_info->height 
    //);
    //while(1){}

// ------------------------------------
// Extra fields 2
    // 8 and 9 are unused for now.

    window_info->sh_flags = (unsigned long) message_buffer[8];
    //window_info->??   = (unsigned long) message_buffer[9];

// ------------------------------------
// Extra fields 3
    // client area rectangle
    window_info->cr_left   = (unsigned long) message_buffer[10];  // cr left 
    window_info->cr_top    = (unsigned long) message_buffer[11];  // cr top
    window_info->cr_width  = (unsigned long) message_buffer[12];  // cr width
    window_info->cr_height = (unsigned long) message_buffer[13];  // cr height

    // #debug
    //printf("libgws-side: cl=%d ct=%d cw=%d ch=%d\n",
    //    window_info->cr_left, 
    //    window_info->cr_top, 
    //    window_info->cr_width, 
    //    window_info->cr_height 
    //);
    //while(1){}

// -----------------------------------------
// Data field (size = 256)

    // border
    // #todo: This is a work in progress
    //window_info->border_width = (unsigned long) message_buffer[14];  // border width

    // #test
    // #todo
    // The canvas for the client area
    // Device conext information
    window_info->ca_canvas_base_address = (unsigned long) message_buffer[15];
    window_info->ca_canvas_width        = (unsigned long) message_buffer[16];
    window_info->ca_canvas_height       = (unsigned long) message_buffer[17];
    window_info->ca_canvas_bpp          = (unsigned long) message_buffer[18];
    window_info->ca_canvas_pitch        = (unsigned long) message_buffer[19];

    // #debug
    //printf ("dc info libgws-side: address=%x w=%d h=%d bpp=%d\n",
    //    message_buffer[15],  // ok
    //    message_buffer[16],  // ok
    //    message_buffer[17],  // fail
    //    message_buffer[18]   // fail
    //);
    //while(1){}

    // The app will need this thing.
    window_info->used = TRUE;
    window_info->magic = 1234;

    // #debug
    //printf ("::: wid=%d msg=%d l1=%d l2=%d \n",
        //window_info->wid, window_info->msg, window_info->long1, window_info->long2 );

    // ok, we got it.
    return (struct gws_window_info_d *) window_info;

fail:
    return NULL;
}

// == get next event ==========================
// Send request:
// Setup the parameters and
// write the data into the file.

static int __gws_get_next_event_request(int fd,int wid)
{
    register int i=0;
    int n_writes = 0;

// Parameters?
    if (fd < 0){
        goto fail;
    }
    // #todo
    //if (wid < 0){
    //    goto fail;
    //}

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = (unsigned long *) libgws_disp->packet;

// Clean the main buffer
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// window id, msg code, ...
    message_buffer[0] = (unsigned long) (wid & 0xFFFFFFFF); 
    message_buffer[1] = GWS_GetNextEvent;
    message_buffer[2] = 0;
    message_buffer[3] = 0;
    // ...
    // message_buffer[4] = 0;
    // message_buffer[5] = 0;

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;
fail:
    return (int) -1;
}

// __gws_get_next_event_response:
// #importante
// As informações devem ficar aqui até que o
// cliente pegue.
// Um ponteiro será devolvido para ele.
static struct gws_event_d *__gws_get_next_event_response ( 
    int fd, 
    struct gws_event_d *event )
{
    register int i=0;
    ssize_t n_reads=0;
// The header
    int wid=0;
    int msg_code=0;
    unsigned long sig1=0;
    unsigned long sig2=0;

    //gws_debug_print ("__gws_get_next_event_response: rd\n"); 

// Parameters:
    if (fd<0){
        return NULL;
    }
    if ((void*) event == NULL){
        return NULL;
    }

    if ((void*) libgws_disp == NULL)
        goto fail0;
    if (libgws_disp->magic != 1234)
        goto fail0;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Clean the local buffer and then populate with some data
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// Read
    n_reads = 
        (ssize_t) recv ( 
                    fd, 
                    libgws_disp->packet, 
                    sizeof(libgws_disp->packet), 
                    0 );
    if (n_reads <= 0)
    { 
        // #debug
        // printf ("__gws_get_next_event_response: Read 0 bytes\n"); 

        event->type = 0;
        event->used = FALSE;
        event->magic = 0;
        return (struct gws_event_d *) event;
    }

// The msg packet

    int msg = (int)  message_buffer[1];
    msg = (msg & 0xFFFF);

    switch (msg){
    case SERVER_PACKET_TYPE_EVENT:
        goto process_event;
        break;
    //case SERVER_PACKET_TYPE_REPLY:
    //case SERVER_PACKET_TYPE_REQUEST:
    //case SERVER_PACKET_TYPE_ERROR:
    default:
        //printf ("__gws_get_next_event_response: Invalid msg code\n"); 
        event->type = 0;
        event->used = FALSE;
        event->magic = 0;
        return (struct gws_event_d *) event;
        break; 
    };

// crazy fail
    //#debug
    //printf ("__gws_get_next_event_response: crazy fail\n"); 
    event->type = 0;
    event->used = FALSE;
    event->magic = 0;
    return (struct gws_event_d *) event;

process_event:

// Get the message sent by the server
    wid      = (int)           message_buffer[0];  // window id
    msg_code = (int)           message_buffer[1];  // message code: (It is an EVENT)
    sig1     = (unsigned long) message_buffer[2];  // Signature 1: 1234
    sig2     = (unsigned long) message_buffer[3];  // Signature 2: 5678

// #data
// A informação esta nos campos 4, 5,6 e 7.

// Checks
// #todo: 
// Check if it is a REPLY message.

    if (msg_code != SERVER_PACKET_TYPE_EVENT){
        debug_print ("__gws_get_next_event_response: msg_code fail\n");
        goto fail0;
    }
    if (sig1 != 1234){
        debug_print ("__gws_get_next_event_response: sig1 fail\n");
        goto fail0;
    }
    if (sig2 != 5678){
        debug_print ("__gws_get_next_event_response: sig2 fail\n");
        goto fail0;
    }

// The event properly
    event->used = FALSE;
    event->magic = 0;

// OK
    if (msg_code == SERVER_PACKET_TYPE_EVENT)
    {
        //printf("__gws_get_next_event_response: WE GOT AN EVENT\n");
    
        event->window = (int) (message_buffer[4] & 0xFFFFFFFF);  // window id
        event->type   = (int) (message_buffer[5] & 0xFFFFFFFF);  // message code
        event->long1  = (unsigned long) message_buffer[6];  // long1
        event->long2  = (unsigned long) message_buffer[7];  // long2

        event->long3  = (unsigned long) message_buffer[8];  // long3
        event->long4  = (unsigned long) message_buffer[9];  // long4

        event->used = TRUE;
        event->magic = 1234;
        //printf ("::: wid=%d msg=%d l1=%d l2=%d \n",
            //event->wid, event->msg, event->long1, event->long2 );
        return (struct gws_event_d *) event;
    }

fail0:
    event->type = 0;
    event->used = FALSE;
    event->magic = 0;
    return NULL;
}

static int __gws_refresh_window_request(int fd, int window)
{
    int n_writes=0;

    //gws_debug_print ("__gws_refresh_window_request: wr\n");

// Parameters:
    if (fd<0){
        goto fail;
    }
    if (window < 0){
        goto fail;
    }

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Populate the header of the buffer.
// WID, msg code, 0, 0. 
    message_buffer[0] = window; 
    message_buffer[1] = GWS_RefreshWindow;
    message_buffer[2] = 0;
    message_buffer[3] = 0;
    //...

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;

fail:
    return (int) -1;
}

static int 
__gws_redraw_window_request ( 
    int fd, 
    int window, 
    unsigned long flags )
{
    int n_writes = 0;

// Parameters:
    if (fd<0){
        goto fail;
    }
    // #todo: Window falidation
    //if (window<0){
    //    goto fail;
    //}

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Window ID, Message code, Flags, 0
    message_buffer[0] = window;
    message_buffer[1] = GWS_RedrawWindow;
    message_buffer[2] = (unsigned long) flags;
    message_buffer[3] = 0;
    //...

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );

    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;

fail:
    return (int) -1;
}

static int 
__gws_change_window_position_request ( 
    int fd, 
    int window, 
    unsigned long x, 
    unsigned long y )
{
    register int i=0;
    int n_writes = 0;

    if (fd<0){
        goto fail;
    }
    // #todo: Window falidation
    //if (window<0){
    //    goto fail;
    //}

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Clean the main buffer
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// wid, message code, x, y.
    message_buffer[0] = (unsigned long) (window & 0xFFFFFFFF);
    message_buffer[1] = GWS_ChangeWindowPosition;
    message_buffer[2] = (unsigned long) x;
    message_buffer[3] = (unsigned long) y;
    //...

// Write
    n_writes = 
        (int) send ( 
                fd,
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;

fail:
    return (int) -1;
}

static int __gws_change_window_position_reponse(int fd)
{
    register int i=0;
    ssize_t n_reads=0;

// #test
// Waiting for response. ==================
// #bugbug
// We can stay in here forever.

    //gws_debug_print ("__gws_change_window_position_reponse: Waiting\n");      

// Parameter:
    if (fd<0){
        goto fail;
    }

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Clean the local buffer,
// and then populate with some data.
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

response_loop:

    n_reads = 
        (ssize_t) recv( 
                    fd, 
                    libgws_disp->packet, 
                    sizeof(libgws_disp->packet), 
                    0 );

    // #danger #bugbug
    // Let's tray again if we read 0 bytes.
    if (n_reads == 0){
        goto response_loop;
    }

    // Se retornou -1 é porque algo está errado com o arquivo.
    if (n_reads < 0){
        gws_debug_print("__gws_change_window_position_reponse: recv fail\n");
        printf         ("__gws_change_window_position_reponse: recv fail\n");
        printf ("Something is wrong with the socket\n");
        exit (1);
    }

// Get the message sent by the server.
    int msg = (int) message_buffer[1];
    switch (msg){
        case SERVER_PACKET_TYPE_REPLY:
            goto process_reply;
            break;
        //case SERVER_PACKET_TYPE_REQUEST: 
        //case SERVER_PACKET_TYPE_EVENT:
        //case SERVER_PACKET_TYPE_ERROR:
        default:
            goto fail;
            break; 
    };

// Process reply
// A resposta tras o window id no início do buffer.

process_reply:

    // #test
    //gws_debug_print ("terminal: Testing close() ...\n"); 
    //close (fd);

    //gws_debug_print ("terminal: bye\n"); 
    //printf ("terminal: Window ID %d \n", message_buffer[0] );
    //printf ("terminal: Bye\n");
    
    // #todo
    // Podemos usar a biblioteca e testarmos
    // vários serviços da biblioteca nesse momento.

    return (int) message_buffer[0];

// Process an event
process_event:
    //gws_debug_print ("__gws_change_window_position_reponse: We got an event\n"); 
    return 0;

fail:
    return (int) -1;
}

static int 
__gws_resize_window_request ( 
    int fd, 
    int window, 
    unsigned long w, 
    unsigned long h )
{
    register int i=0;
    int n_writes = 0;

    if (fd<0){
        goto fail;
    }
    // #todo: Window falidation
    //if (window<0){
    //    goto fail;
    //}

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Clean the main buffer
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// wid, message code, w, h.
    message_buffer[0] = window;
    message_buffer[1] = GWS_ResizeWindow;
    message_buffer[2] = w;
    message_buffer[3] = h;
    // ...

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;

fail:
    return (int) -1;
}

static int __gws_resize_window_reponse(int fd)
{
    register int i=0;
    ssize_t n_reads=0;

// Waiting for response.
// Espera para ler a resposta. 
// Esperando com yield como teste.
// Isso demora, pois a resposta só será enviada depois de
// prestado o servido.
// obs: Nesse momento deveríamos estar dormindo.

    //gws_debug_print ("__gws_resize_window_reponse: Waiting ...\n");      

// #todo
// Podemos checar antes se o fd 
// representa um objeto que permite leitura.
// Pode nem ser possível.
// Mas como sabemos que é um soquete,
// então sabemos que é possível ler.

    // gws_debug_print ("__gws_resize_window_reponse: rd\n");

// #caution
// Waiting for response.
// We can stay here for ever.

// Parameter:
    if (fd<0){
        goto fail;
    }

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Clean the local buffer and then populate with some data.
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

response_loop:

    n_reads = 
        (ssize_t) recv( 
                    fd, 
                    libgws_disp->packet, 
                    sizeof(libgws_disp->packet), 
                    0 );

    //if (n_reads<=0){
    //    goto response_loop;
    //}
    
    // Se retornou 0, podemos tentar novamente.
    if (n_reads == 0){
        goto response_loop;
    }
    
    // Se retornou -1 é porque algo está errado com o arquivo.
    if (n_reads < 0){
        gws_debug_print ("__gws_resize_window_reponse: recv fail\n");
        printf          ("__gws_resize_window_reponse: recv fail\n");
        printf ("Something is wrong with the socket\n");
        exit (1);
    }

// Get the message sent by the server.
    int msg = (int) message_buffer[1];
    switch (msg){
        case SERVER_PACKET_TYPE_REPLY:
            goto process_reply;
            break;
        //case SERVER_PACKET_TYPE_REQUEST:
        //case SERVER_PACKET_TYPE_EVENT:
        //case SERVER_PACKET_TYPE_ERROR:
        default:
            goto fail;
            break; 
    };

// Process reply.
// A resposta tras o window id no início do buffer.
process_reply:

    // #test
    //gws_debug_print ("terminal: Testing close() ...\n"); 
    //close (fd);

    //gws_debug_print ("terminal: bye\n"); 
    //printf ("terminal: Window ID %d \n", message_buffer[0] );
    //printf ("terminal: Bye\n");
    
    // #todo
    // Podemos usar a biblioteca e testarmos
    // vários serviços da biblioteca nesse momento.

    //return 0;
    return (int) message_buffer[0];

// Process an event.
process_event:
    // gws_debug_print ("__gws_resize_window_reponse: We got an event\n"); 
    return 0;
fail:
    return (int) -1;
}

// == refresh rectangle ========

static int 
__gws_refresh_rectangle_request (
    int fd,
    unsigned long left,
    unsigned long top,
    unsigned long width,
    unsigned long height )
{
    int n_writes = 0;

    if (fd<0){
        goto fail;
    }

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// 0, message code, 0, 0.
    message_buffer[0] = (unsigned long) 0;
    message_buffer[1] = (unsigned long) GWS_RefreshRectangle;
    message_buffer[2] = (unsigned long) 0;
    message_buffer[3] = (unsigned long) 0;
// l, t, w, h.
    message_buffer[4] = (unsigned long) (left   & 0xFFFF); 
    message_buffer[5] = (unsigned long) (top    & 0xFFFF); 
    message_buffer[6] = (unsigned long) (width  & 0xFFFF); 
    message_buffer[7] = (unsigned long) (height & 0xFFFF ); 
// More?
    //message_buffer[?] = (unsigned long) 0; 
    //message_buffer[?] = (unsigned long) 0; 
    // ...

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;

fail:
    return (int) -1;
}

// Response
// A sincronização nos diz que já temos um reply.
static int __gws_refresh_rectangle_response(int fd)
{
    register int i=0;
    ssize_t n_reads=0;

    //gws_debug_print ("__gws_refresh_rectangle_response: rd\n");      

    if (fd<0){
        goto fail;
    }

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Clean the local buffer,
// and then populate with some data.
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// Read
    n_reads = 
        (ssize_t) recv( 
                    fd, 
                    libgws_disp->packet, 
                    sizeof(libgws_disp->packet), 
                    0 );
    if (n_reads <= 0){
        goto fail;
    }

// Get the message sent by the server.

    int msg   = (int) message_buffer[1];
    int value = (int) message_buffer[2];

    switch (msg){
        case SERVER_PACKET_TYPE_REPLY:
            return (int) value;
            break;
        //case SERVER_PACKET_TYPE_REQUEST:
        //case SERVER_PACKET_TYPE_EVENT:
        //case SERVER_PACKET_TYPE_ERROR:
        default:
            goto fail;
            break; 
    };

fail:
    return (int) -1;
}

// ==== draw rectangle ================================================

static int 
__gws_draw_rectangle_request (
    int fd,
    int wid,
    unsigned long left,
    unsigned long top,
    unsigned long width,
    unsigned long height,
    unsigned int color,
    int fill,
    unsigned long rop )
{
    int n_writes = 0;

    if (fd<0){
        goto fail;
    }
    if (wid<0){
        goto fail;
    }

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// wid, message code, 0, 0.
    message_buffer[0] = (unsigned long) (wid & 0xFFFFFFFF);    // wid
    message_buffer[1] = (unsigned long) GWS_DrawRectangle;  // msgcode
    message_buffer[2] = (unsigned long) 0;
    message_buffer[3] = (unsigned long) 0;

// l, t, w, h.
    message_buffer[4] = (unsigned long) (left   & 0xFFFF); 
    message_buffer[5] = (unsigned long) (top    & 0xFFFF); 
    message_buffer[6] = (unsigned long) (width  & 0xFFFF); 
    message_buffer[7] = (unsigned long) (height & 0xFFFF); 

// More?
    message_buffer[8]  = (unsigned long) (color & 0xFFFFFFFF); 
    message_buffer[9]  = (unsigned long) (fill  & 0xFFFFFFFF); 
    message_buffer[10] = (unsigned long) rop; 
    // ...

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;

fail:
    return (int) -1;
}

// Response
// A sincronização nos diz que já temos um reply.
static int __gws_draw_rectangle_response(int fd)
{
    register int i=0;
    ssize_t n_reads=0;

    //gws_debug_print ("__gws_draw_rectangle_response: rd\n");      

    if (fd<0){
        goto fail;
    }

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Clean the local buffer,
// and then populate with some data.
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// Read
    n_reads = 
        (ssize_t) recv( 
                    fd, 
                    libgws_disp->packet, 
                    sizeof(libgws_disp->packet), 
                    0 );
    if (n_reads <= 0){
        goto fail;
    }

// Get the message sent by the server.

    int msg   = (int) message_buffer[1];
    int value = (int) message_buffer[2];

    switch (msg){
        case SERVER_PACKET_TYPE_REPLY:
            return (int) value;
            break;
        //case SERVER_PACKET_TYPE_REQUEST:
        //case SERVER_PACKET_TYPE_EVENT:
        //case SERVER_PACKET_TYPE_ERROR:
        default:
            goto fail;
            break; 
    };

fail:
    return (int) -1;
}
//============================================


// Clone and execute - request.
static int 
__gws_clone_and_execute_request (
    int fd,
    unsigned long arg1,
    unsigned long arg2,
    unsigned long arg3,
    unsigned long arg4,
    const char *string )
{
    register int i=0;
    int n_writes = 0;

// Parameters:
    if (fd<0){
        goto fail;
    }
// path
    if ((void*) string == NULL)
        goto fail;
    if (*string == 0)
        goto fail;

    size_t StringSize=0;
    StringSize = (size_t) strlen(string);
    if (StringSize <= 0)
        goto fail;
    if (StringSize > 250)
        goto fail;


    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Clean the main buffer
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// 0, msg code, 0, 0
    message_buffer[0] = 0;
    message_buffer[1] = 9099;
    message_buffer[2] = 0;
    message_buffer[3] = 0;
// 4 arguments
    message_buffer[4] = (unsigned long) arg1;
    message_buffer[5] = (unsigned long) arg2;
    message_buffer[6] = (unsigned long) arg3;
    message_buffer[7] = (unsigned long) arg4;

// String support
// Fill the string buffer.
    static int string_off=8;
    char *p = (char *) &message_buffer[string_off];
    memset(p, 0, 250);
    for (i=0; i<StringSize; i++)
    {
        *p = *string;
        p++;
        string++;
    };

    *p = 0;  // Finalize
    p++;
    *p = 0;  // Finalize again

// Write
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );

    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;
fail:
    return (int) -1;
}

// clone and execute - response.
// Waiting for response.
// Espera para ler a resposta. 
// Esperando com yield como teste.
// Isso demora, pois a resposta só será enviada depois de
// prestado o servido.
// obs: Nesse momento deveríamos estar dormindo.
// #todo
// Podemos checar antes se o fd 
// representa um objeto que permite leitura.
// Pode nem ser possível.
// Mas como sabemos que é um soquete,
// então sabemos que é possível ler.
static int __gws_clone_and_execute_response(int fd)
{
    ssize_t n_reads=0;

// Parameter:
    if (fd<0){
        goto fail;
    }

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// #caution
// Waiting for response.
// We can stay here for ever.

response_loop:

// Read
    n_reads = 
        (ssize_t) recv(
                    fd, 
                    libgws_disp->packet, 
                    sizeof(libgws_disp->packet), 
                    0 );

    //if (n_reads<=0){
    //    goto response_loop;
    //}
    
    // Se retornou 0, podemos tentar novamente.
    if (n_reads == 0){
        goto response_loop;
    }
    
    // Se retornou -1 é porque algo está errado com o arquivo.
    if (n_reads < 0){
        //gws_debug_print ("__gws_clone_and_execute_response: recv fail.\n");
        printf          ("__gws_clone_and_execute_response: recv fail\n");
        //printf ("Something is wrong with the socket.\n");
        goto fail;
        //exit (1);
    }

// Get the message sent by the server.
    int msg = (int) message_buffer[1];    
    switch (msg){
        case SERVER_PACKET_TYPE_REPLY:
            goto process_reply;
            break;
        //case SERVER_PACKET_TYPE_REQUEST:
        //case SERVER_PACKET_TYPE_EVENT:            
        //case SERVER_PACKET_TYPE_ERROR:
        default:
            goto fail;
            break; 
    };

// Process reply
// A resposta tras o window id no início do buffer.
process_reply:

    // #test
    //gws_debug_print ("terminal: Testing close() ...\n"); 
    //close (fd);

    //gws_debug_print ("terminal: bye\n"); 
    //printf ("terminal: Window ID %d \n", message_buffer[0] );
    //printf ("terminal: Bye\n");

    // #todo
    // Podemos usar a biblioteca e testarmos
    // vários serviços da biblioteca nesse momento.

    return (int) message_buffer[0];

// Process an event
process_event:
    // gws_debug_print ("__gws_clone_and_execute_response: We got an event\n"); 
    return 0;
fail:
    return (int) -1;
}

// Create window - request.
// #todo
// Describe all the parameter
static int 
__gws_createwindow_request (
    int fd,
    unsigned long left,
    unsigned long top,
    unsigned long width,
    unsigned long height,
    unsigned int bg_color,
    unsigned long type,
    unsigned long status,
    unsigned long state,
    unsigned long style,
    unsigned long parent,
    const char *name )
{
    register int i=0;
    int n_writes=0;
    char *Name;
    char LocalName[256];
    int client_pid = (int) rtl_current_process();
    int client_tid = (int) rtl_current_thread();

    if (fd<0){
        goto fail;
    }

// name
    if ((void*) name == NULL)
        goto fail;
    if (*name == 0)
        goto fail;

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Clean the main buffer
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// wid, message code, long1, long2.
    message_buffer[0] = 0;
    message_buffer[1] = GWS_CreateWindow;
    message_buffer[2] = status;
    message_buffer[3] = state;
// l,t,w,h
// These are the outer values.
// Including the border if it has one.
    message_buffer[4] = (unsigned long)(left   & 0xFFFF);
    message_buffer[5] = (unsigned long)(top    & 0xFFFF);
    message_buffer[6] = (unsigned long)(width  & 0xFFFF);
    message_buffer[7] = (unsigned long)(height & 0xFFFF);
// background color
    message_buffer[8] = (unsigned long)(bg_color & 0xFFFFFFFF);
// type
    message_buffer[9] = (unsigned long)(type & 0xFFFFFFFF);
// parent window id.
    message_buffer[10] = parent;
// #test
// style
// 0x0001 maximized
// 0x0002 minimized
// 0x0004 fullscreen
// ...
    message_buffer[11] = style;
// Client pid
    message_buffer[12] = client_pid;
// Client tid
    message_buffer[13] = client_tid;

// ------

// Local pointer
    Name = name;
    if ((void*) Name == NULL){
        Name = title_when_no_title;
    }

    size_t StringSize = 0;
    StringSize = (size_t) strlen(Name);
    if (StringSize <= 0)
        goto fail;
    if (StringSize > 250)
        goto fail;

    // Local name
    memset(LocalName, 0, 256);
    sprintf(LocalName, Name);

// String support
// Set up the string starting in the offset '14'.
    //int max=250;
    int string_off=14;
    char *p = (char *) &message_buffer[string_off];
    memset(p, 0, 250);
    for (i=0; i<StringSize; i++)
    {
        //*p = *Name;   // Put the char into the message buffer.
        //p++;
        //Name++;
        *p = LocalName[i];
        p++;
    };

    *p = 0;  // Finalize
// ------

// Write
    //n_writes = -1;
    n_writes = 
        (int) send ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );
    if (n_writes <= 0){
        goto fail;
    }
    return (int) n_writes;

fail:
    return (int) (-1);
}

// Create window - response.
// A sincronização nos diz que já temos um reply.
// Waiting for response.
// Espera para ler a resposta. 
// Esperando com yield como teste.
// Isso demora, pois a resposta só será enviada depois de
// prestado o servido.
// obs: Nesse momento deveríamos estar dormindo.
// #todo
// Podemos checar antes se o fd 
// representa um objeto que permite leitura.
// Pode nem ser possível.
// Mas como sabemos que é um soquete,
// então sabemos que é possível ler.

static wid_t __gws_createwindow_response(int fd)
{
    register int i=0;
    ssize_t n_reads=0;

    if (fd<0){
        goto fail;
    }

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// Clean the local buffer and 
// then populate with some data that came from the server.
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// Read
    n_reads = 
        (ssize_t) recv ( 
                fd, 
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );

// #bugbug
// If we do not read the file, so the flag will not switch
// and we will not be able to write into the socket.

    if (n_reads <= 0){
        goto fail;
    }

// Get wid and msg code.
    wid_t wid = (int) message_buffer[0];
    int   msg = (int) message_buffer[1];

// Reply is the only valid message code here
    switch (msg){
    case SERVER_PACKET_TYPE_REPLY: 
        return (wid_t) wid;
        break;
    // case SERVER_PACKET_TYPE_REQUEST:
    // case SERVER_PACKET_TYPE_EVENT:
    // case SERVER_PACKET_TYPE_ERROR:
    default:  
        goto fail;
        break;
    };

fail:
    return (wid_t) -1;
}

//
// == Functions ===================================
//

// System interrupt. (syscall)
void *gws_system_call ( 
    unsigned long a, 
    unsigned long b, 
    unsigned long c, 
    unsigned long d )
{
    return (unsigned long) sc80(a,b,c,d);
}

// Debug via serial port. (COM1)
void gws_debug_print(const char *string)
{
    if ((void*) string == NULL){
        return;
    }
    if (*string == 0){
        return;
    }
    gws_system_call ( 
        289, 
        (unsigned long) string,
        (unsigned long) string,
        (unsigned long) string );
}

// Initialize the library
int gws_initialize_library(void)
{
    pid_t ws_pid = -1;    // PID do window server
    int __ApplicationFD = -1;

    __gws_clear_msg_buff();

    ws_pid = (pid_t) gws_initialize_connection();
    if (ws_pid < 0){
        gws_debug_print("gws_initialize_library: [fail] ws_pid\n");
        goto fail;
    }

// #todo:
// #importante
// We need to alloc memory to the CurrentEvent struct.
// So we need the libc support. 
// Check the compilation and include the libc. ???

    //CurrentEvent = (void *) gws_malloc(sizeof(struct gws_event_d));

    return 0;
    // return (int) ws_pid;
fail:
    return (int) -1;
}

void *gws_malloc(size_t size)
{
    if (size <= 0){
        size = 1;
    }
    return (void*) malloc(size);
}

void gws_free(void *ptr)
{
    if ((void*) ptr == NULL){
        return;
    }
    free(ptr);
}

// Send async request.
// Single data. (1 data)
// No response.
// #todo
// List some standard commands accepted by the ws.
// IN: 
// fd, request number, subrequest.
// #todo: We need a list of services we can all with this function.
void
gws_async_command ( 
    int fd, 
    unsigned long request,
    unsigned long sub_request,
    unsigned long data )
{
    int n_writes=0;
    int Value=0;
    register int i=0;

// Enviamos um request para o servidor.
// Precisamos mesmo de um loop para isso?
// Write!
// Se foi possível enviar, então saimos do loop.  
// Nesse caso, corremos o risco de ficarmos presos
// caso não seja possível escrever.

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = 
        (unsigned long *) libgws_disp->packet;

// --------------------
// Clear the main buffer
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// wid, message code, request, subrequest, data1
// #todo: 
// We need a list of services we can all with this function.
// We can deliver more data if we want.
    message_buffer[0] = 0;
    message_buffer[1] = GWS_AsyncCommand;
    message_buffer[2] = request;
    message_buffer[3] = sub_request;
    message_buffer[4] = data;  // data1
    // ...

// Parameters
    if (fd<0){
        debug_print("gws_async_command: fd\n");
        goto fail;
    }
// ...

// Sending ...
    n_writes = 
        (int) send ( 
            fd,
            libgws_disp->packet, 
            sizeof(libgws_disp->packet), 
            0 );

    if (n_writes <= 0){
        goto fail;
    }

// Sync
    rtl_set_file_sync(fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST);

// No return
    while (1){
        Value = (int) rtl_get_file_sync(fd, SYNC_REQUEST_GET_ACTION);
        // Essa é a sincronização esperada.
        // Não teremos uma resposta, mas precisamos
        // conferir a sincronização.
        //if (Value == ACTION_REQUEST){}
        if (Value == ACTION_NULL )  { goto done; }
        if (Value == ACTION_ERROR ) { goto done; }
        //#debug
        gws_debug_print ("gws_async_command: Waiting sync flag\n"); 
    };

done:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return;

fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return; 
}

// Send async request.
// Multiple data. (4 data)
void
gws_async_command2 ( 
    int fd, 
    unsigned long request,
    unsigned long sub_request,
    unsigned long data1,
    unsigned long data2,
    unsigned long data3,
    unsigned long data4 )
{
    register int i=0;
    int n_writes=0;
    int Value=0;

    // #debug
    // gws_debug_print ("gws_async_command2: send...\n"); 

// Enviamos um request para o servidor.
// Precisamos mesmo de um loop para isso?
// Write!
// Se foi possível enviar, então saimos do loop.  
// Nesse caso, corremos o risco de ficarmos presos
// caso não seja possível escrever.

    if ((void*) libgws_disp == NULL)
        goto fail;
    if (libgws_disp->magic != 1234)
        goto fail;
    unsigned long *message_buffer = (unsigned long *) libgws_disp->packet;

// --------------------
// Clean the main buffer
    for (i=0; i<512; i++){
        libgws_disp->packet[i] = 0;
    };

// wid, msg code, request, subrequest.
// #todo: We need a list of services we can all with this function.
    message_buffer[0] = 0;
    message_buffer[1] = GWS_AsyncCommand;
    message_buffer[2] = request;
    message_buffer[3] = sub_request;

// Data field
// #todo: We can deliver more data if we want
    message_buffer[4] = (unsigned long) data1;
    message_buffer[5] = (unsigned long) data2;
    message_buffer[6] = (unsigned long) data3;
    message_buffer[7] = (unsigned long) data4;
    // ...

    if (fd<0){
        debug_print("gws_async_command2: fd\n");
        goto fail;
    }

    n_writes = 
        (int) send ( 
                fd,
                libgws_disp->packet, 
                sizeof(libgws_disp->packet), 
                0 );

    if (n_writes <= 0){
        goto fail;
    }

// Sync
    rtl_set_file_sync ( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// No return
    while (1){
        Value = (int) rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        // Essa é a sincronização esperada.
        // Não teremos uma resposta, mas precisamos
        // conferir a sincronização.
        //if (Value == ACTION_REQUEST){}
        if (Value == ACTION_NULL )  { goto done; }
        if (Value == ACTION_ERROR ) { goto done; }
        //#debug
        gws_debug_print ("gws_async_command2: Waiting sync flag\n"); 
    };

done:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return;

fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return; 
}

// Draw char.
void 
gws_draw_char (
    int fd, 
    int window,
    unsigned long x,
    unsigned long y,
    unsigned int color,
    unsigned int ch )
{
    int Response=0;
    int Value=0;
    int req_status = -1;
    unsigned int Color = (unsigned int) color;

// Parameters:
    if (fd<0)    {goto fail;}
    if (window<0){goto fail;}

// Request
// fd, wid, l, t, color, char.
    req_status = 
        __gws_drawchar_request (
            (int) fd,
            (int) window,
            (unsigned long) x,
            (unsigned long) y,
            (unsigned int) Color,
            (unsigned int) (ch & 0xFF) );
    if (req_status <= 0){
        goto fail;
    }
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
    //gws_debug_print("gws_draw_char: response\n");
    while (1){
        Value = rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        //if (Value == ACTION_REPLY ) { break; }
        if (Value == ACTION_ERROR ) { goto done; }
        if (Value == ACTION_NULL )  { goto done; }  // No reponse
    };

done:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return;
fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return;
}

// Draw text
void 
gws_draw_text (
    int fd, 
    int window,
    unsigned long x,
    unsigned long y,
    unsigned int color,
    const char *string )
{
    int response =0;
    int Value=0;
    int req_status = -1;
    register int count=0;

// Parameters:
    if (fd<0)    { goto fail; }
    if (window<0){ goto fail; }
// String validation.
    if ((void*) string == NULL)
        goto fail;
    if (*string == 0){
        goto fail;
    }

// Request
// IN: fd, window, x, y, color, string
    for (count=0; count<8; count++){
    req_status = 
        (int) __gws_drawtext_request (
                (int) fd,
                (int) window,
                (unsigned long) x,
                (unsigned long) y,
                (unsigned int) color,
                (const char *) string );

    //if (req_status <= 0){
        //goto fail;
    //}
    if (req_status > 0){
        break;
    }
    };

    if (req_status <= 0){
        goto fail;
    }

    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// ---------------------------------
// No response
// Response
// Waiting to read the response.
    //gws_debug_print("gws_draw_text: response\n");
    while (1){
        Value = rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        //if (Value == ACTION_REPLY ) { break; }
        if (Value == ACTION_ERROR ) { goto done; }
        if (Value == ACTION_NULL )  { goto done; }  // No reponse
        
        gws_debug_print("gws_draw_text: Waiting sync flag\n"); 
    };

done:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return; 
fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return; 
}

// Inject a text into the text buffer of a window.
// Editbox only
// No reply
void 
gws_set_text (
    int fd, 
    int window,
    unsigned long x,
    unsigned long y,
    unsigned int color,
    const char *string )
{
    int response =0;
    int Value=0;
    int req_status = -1;

// Parameters:
    if (fd<0)    {goto fail;}
    if (window<0){goto fail;}
    if ((void*) string == NULL)
        goto fail;
    if (*string == 0){
        goto fail;
    }

// Request
// IN: fd, window, x, y, color, string
    req_status = 
        (int) __gws_settext_request (
                (int) fd,
                (int) window,
                (unsigned long) x,
                (unsigned long) y,
                (unsigned long) (color & 0xFFFFFFFF),
                (char *) string );
    if (req_status <= 0){
        goto fail;
    }
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
    //gws_debug_print("gws_draw_text: response\n");
    while (1){
        Value = rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        //if (Value == ACTION_REPLY ) { break; }
        if (Value == ACTION_ERROR ) { goto done; }
        if (Value == ACTION_NULL )  { goto done; }  // No reponse
    };

done:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return;
fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return;
}

// Get a text from the text buffer of a window.
// Editbox only
int 
gws_get_text (
    int fd, 
    int window,
    unsigned long x,
    unsigned long y,
    unsigned int color,
    const char *string )
{
    int Value=0;
    int req_status = -1;
    char *where;

    where = string;

// Parameters:
    if (fd<0)    {goto fail;}
    if (window<0){goto fail;}

    if ((void*) string == NULL)
        goto fail;
    if (*string == 0)
        goto fail;

// Request
// IN: fd, window, x, y, color, string
    req_status = 
        (int) __gws_gettext_request (
                (int) fd,
                (int) window,
                (unsigned long) x,
                (unsigned long) y,
                (unsigned long) (color & 0xFFFFFFFF),
                (char *) string );
    if (req_status<=0){
        goto fail;
    }
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
    //gws_debug_print("gws_draw_text: response\n");
    while (1){
        Value = rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        if (Value == ACTION_REPLY ) { break; }
        if (Value == ACTION_ERROR ) {goto fail;}
        if (Value == ACTION_NULL )  {goto fail;}  //no reponse. (syncronous)
    };

    int c=0;
    char *p;
    p = (char *) __gws_gettext_response(fd);
    if ((void*) p == NULL){
        printf("gws_get_text: Invalid p\n");
        goto fail;
    }

// Copy from 'p' to 'where'.
// 'where' is given by the app.
    if ((void*) p != NULL)
    {
        if ((void*) where != NULL)
        {
            for (c=0; c<64; c++)
            {
                *where = *p;
                where++;
                p++;
            };
        }
    }

    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return 0;  // OK
fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (int) -1;
}

// clone and execute
// No reply
int 
gws_clone_and_execute2 (
    int fd, 
    unsigned long arg1,
    unsigned long arg2,
    unsigned long arg3,
    unsigned long arg4,
    const char *string )
{
    int response=0;
    int Value=0;
    int req_status = -1;

// Parameters:
    if (fd<0){
        goto fail;
    }
// path
    if ((void*) string == NULL)
        goto fail;
    if (*string == 0)
        goto fail;

// Request
// IN: fd, window, x, y, color, string
    req_status = 
        (int) __gws_clone_and_execute_request (
                (int) fd,
                (unsigned long) arg1,
                (unsigned long) arg2,
                (unsigned long) arg3,
                (unsigned long) arg4,
                (const char *) string );
    if (req_status <= 0){
        goto fail;
    }
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
    //gws_debug_print("gws_draw_text: response\n");
    while (1){
        Value = rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        if (Value == ACTION_REPLY ) { break; }
        if (Value == ACTION_ERROR ) { goto fail; }
        if (Value == ACTION_NULL )  { goto fail; }  //no reponse. (syncronous)
    };

    response = (int) __gws_clone_and_execute_response(fd);

    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (int) response;

fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (int) -1;
}

// ========================================================
// Try to execute the command line in the prompt[] buffer.
void gws_clone_and_execute_from_prompt(int fd)
{
    char filename_buffer[32];  //8+3+1
// Limits:
// + The prompt[] limit is BUFSIZ = 1024;
// + The limit for the write() operation is 512 for now.
    size_t WriteLimit = 512;

// Clean the buffer
    memset(filename_buffer,0,32);

    if (fd < 0){
        goto fail;
    }
// Empty buffer
    if (*prompt == 0){
        goto fail;
    }

// Clone
// #important:
// For now the system will crash if the
// command is not found.
// #bugbug
// We are using the whole 'command line' as an argument.
// We need to work on that routine of passing
// the arguments to the child process.
// See: rtl.c
// Stop using the embedded shell.

// rebubina o arquivo de input.
    //rewind(__terminal_input_fp);
    
// ==================================

//
// Send commandline via stdin.
//

// Write it into stdin.
// It's working
// See: crt0.c

    //rewind(stdin);
    //prompt[511]=0;
    //write(fileno(stdin), prompt, 512);

    //fail
    //fprintf(stdin,"One Two Three ...");
    //fflush(stdin);

/*
// it's working
    char *shared_buffer = (char *) 0x30E00000;  //extra heap 3.
    sprintf(shared_buffer,"One Two Three ...");
    shared_buffer[511] = 0;
*/

// ==================================

//
// Get filename
//

// #bugbug
// The command line accepts only one word
// and the command line has too many words.

// #todo
// Create a method.
// int rtl_get_first_word_in_a_string(char *buffer_pointer, char *string);

    register int ii=0;
    char *p;
    p = prompt;

    while (1)
    {
        // Se tem tamanho o suficiente ou sobra.
        // 0~7 | 8 | 9~11
        if (ii >= 12){
            filename_buffer[12] = 0;  //finalize
            break;
        }

        // Se o tamanho esta no limite.
        
        // 0, space or tab.
        // Nao pode haver espace no nome do programa.
        // Depois do nome vem os parametros.
        if ( *p == 0 || 
             *p == ' ' ||
             *p == '\t' )
        {
            // Finalize the buffer that contain the image name
            filename_buffer[ii] = 0;
            break;
        }

        // Printable
        // Put the char into the buffer.
        // What are these chars? 
        // It includes symbols? Or just letters?
        if ( *p >= 0x20 && *p <= 0x7F )
        {
            filename_buffer[ii] = (char) *p;
        }

        p++;    // next char in the command line.
        ii++;   // next byte into the filename buffer.
    };

//
// Parse the filename inside its local buffer.
//

    register int i=0;
// Is it a valid extension?
// Pois podemos executar sem extensão.
    int isValidExt = FALSE;
    int dotWasFound = FALSE;
    int dot_found_in = 0;

// Look up for the first occorence of '.'.
// 12345678.123 = (8+1+3) = 12
// 0~7 | 8 | 9~11
    for (i=0; i<12; i++)
    {
        // The command name can't have these chars.
        // It means that we reached the end of the command name.
        // Maybe we have parameters after the name, maybe not.
        if ( filename_buffer[i] == 0 || 
             filename_buffer[i] == ' ' ||
             filename_buffer[i] == '\t' )
        {
            break;
        }        

        if (filename_buffer[i] == '.')
        {
            dotWasFound = TRUE;
            dot_found_in = i;
            isValidExt = FALSE;
            break;
        }
    };

// ----------------
// '.' was NOT found, but the filename is bigger than 8 bytes.
// The limit for the '.' if the byte 8. '01234567.'
    if (dotWasFound != TRUE)
    {
        //dot_found_in
        if (i > 8){
            printf("libgws: Long command name\n");
            goto fail;
        }
    }

// ----------------
// '.' was found.
// Se temos um ponto e 
// o que segue o ponto não é 'bin' ou 'BIN',
// entao a estencao e' invalida.

    if (dotWasFound == TRUE){
    if (filename_buffer[i] == '.')
    {
        // Ainda nao temos uma extensao valida.
        // Encontramos um ponto,
        // mas ainda não sabemos se a extensão é valida
        // ou não.
        // isInvalidExt = TRUE;
        
        // Valida a extensao se os proximos chars forem "bin".
        if ( filename_buffer[i+1] == 'b' &&
             filename_buffer[i+2] == 'i' &&
             filename_buffer[i+3] == 'n'  )
        {
            isValidExt = TRUE;
        }

        // Valida a extensao se os proximos chars forem "BIN".
        if ( filename_buffer[i+1] == 'B' &&
             filename_buffer[i+2] == 'I' &&
             filename_buffer[i+3] == 'N'  )
        {
            isValidExt = TRUE;
        }
    }
    }

// No extension
// The dot was found, but the extension is invalid.
// Invalid extension.
    if (dotWasFound == TRUE)
    {
        if (isValidExt != TRUE){
            printf("libgws: Invalid extension in command name\n");
            goto fail;
        }
    }

//
// Clone and execute.
//

//#todo
// Tem que limpar o buffer do arquivo em ring0, 
// antes de escrever no arquivo.

// cmdline:
// Only if the name is a valid name.
    rewind(stdin);
    //off_t v=-1;
    //v=lseek( fileno(stdin), 0, SEEK_SET );
    //if (v!=0){
    //    printf("testing lseek: %d\n",v);
    //    asm("int $3");
    //}

// Finalize the command line.
// Nao pode ser maior que o buffer.
    if (WriteLimit > PROMPT_MAX_DEFAULT){
        WriteLimit = PROMPT_MAX_DEFAULT;
    }
    int __LastChar = (int) (WriteLimit-1);
    prompt[__LastChar]=0;

    // #debug
    // OK!
    //printf("promt: {%s}\n",prompt);
    //asm ("int $3");

// #bugbug: 
// A cmdline ja estava dentro do arquivo
// antes de escrevermos. Isso porque pegamos mensagens de
// teclado de dentro do sdtin.
// Tambem significa que rewind() não funcionou.
// #test
// Nao pode ser maior que o limite atual para operaçoes de escrita.
    if (WriteLimit > 512){
        WriteLimit = 512;
    }
    //write(fileno(stdin), "dirty", 5);
    write(fileno(stdin), prompt, WriteLimit);

    //rtl_clone_and_execute(filename_buffer);
    //rtl_clone_and_execute(prompt);
    //rtl_clone_and_execute("shutdown.bin");
    // while(1){}
        
    // #todo #test
    // This is a method for the whole routine above.
    // rtl_execute_cmdline(prompt);

// clone and execute via ws.
// four arguments and a string pointer.

    int res = -1;

    //gws_clone_and_execute2(
    //    fd,
    //    0,0,0,0,
    //    "reboot.bin" );

    res = (int) gws_clone_and_execute2( fd, 0, 0, 0, 0, filename_buffer );
    if (res<0){
        //#debug #todo: do not use printf.
        //printf("gws_clone_and_execute2: fail\n");
    }

// #bugbug
// breakpoint
// something is wrong when we return here.
    
    //printf("terminal: breakpoint\n");
    //while(1){}

// #bugbug: 
// Se não estamos usando então
// o terminal vai sair do loop de input e fechar o programa.
    
    //isUsingEmbeddedShell = FALSE;
    //return;

    //printf("Command not found\n");
done:
    __gws_clear_msg_buff();
    return;
fail:
    __gws_clear_msg_buff();
    return;
}

/*
// #todo
// Services.
// This is a dialog with the library.
// We can use this for services just like initialization, shutdown ...
// IN: service number, ...
*/
void *gws_services ( 
    int service,
    unsigned long arg2,
    unsigned long arg3,
    unsigned long arg4 )
{
    // #todo
    //printf("gws_services: #todo\n");
    return NULL;
}

// gws_send_message_to_process:
// Envia uma mensagem para a thread de controle de um dado processo.
// Dado o PID.
// #obs
// Dá pra criar uma função semelhante, 
// que use estrutura ao invés de buffer.

int
gws_send_message_to_process ( 
    int pid, 
    int window, 
    int message,
    unsigned long long1,
    unsigned long long2 )
{
    unsigned long message_buffer[8];
    unsigned long Value=0;

    if (pid<0){
        gws_debug_print ("gws_send_message_to_process: pid\n");
        goto fail;
    }
    //if(message<0){
    //    goto fail;
    //}

// wid, message code, long1, long2.
    message_buffer[0] = (unsigned long) (window & 0xFFFFFFFF);
    message_buffer[1] = (unsigned long) (message & 0xFFFFFFFF);
    message_buffer[2] = (unsigned long) long1;
    message_buffer[3] = (unsigned long) long2;

    message_buffer[4] = 0;  // this pid
    message_buffer[5] = 0;  // tid
    // ...

    Value = 
        (unsigned long) gws_system_call ( 
                            112, 
                            (unsigned long) &message_buffer[0], 
                            (unsigned long) (pid & 0xFFFFFFFF), 
                            (unsigned long) (pid & 0xFFFFFFFF) );

// #todo
// Error message
    return (int) (Value & 0xF);
fail:
    return (int) -1;
}

// gws_send_message_to_thread:
// Envia uma mensagem para uma thread.
int 
gws_send_message_to_thread ( 
    int tid, 
    int window, 
    int message,
    unsigned long long1,
    unsigned long long2 )
{
    unsigned long message_buffer[8];
    unsigned long Value=0;

    if (tid<0){
        gws_debug_print ("gws_send_message_to_thread: tid\n");
        goto fail;
    }

// wid, message code, long1, long2
    message_buffer[0] = (unsigned long) (window & 0xFFFFFFFF);
    message_buffer[1] = (unsigned long) (message & 0xFFFFFFFF);
    message_buffer[2] = (unsigned long) long1;
    message_buffer[3] = (unsigned long) long2;

    message_buffer[4] = 0;  // this tid
    message_buffer[5] = 0;  // tid
    // ...

    Value = 
        (unsigned long) gws_system_call ( 
                            117, 
                            (unsigned long) &message_buffer[0], 
                            (unsigned long) (tid & 0xFFFFFFFF), 
                            (unsigned long) (tid & 0xFFFFFFFF) );

// #todo
// Error message
    return (int) (Value & 0xF);
fail:
    return (int) -1;
}

// Reboot via ws.
// gwssrv.bin has the permission for this job.
void gws_reboot(int fd)
{
    if (fd<0){
        return;
    }
    // 89
    gws_async_command(fd,ASYNC_REQUEST_REBOOT,0,0);
}

// Poweroff via display server.
// It launches the shutdown application.
void gws_shutdown(int fd)
{
    if (fd<0){
        return;
    }
    // 22
    gws_async_command(fd,ASYNC_REQUEST_LAUNCH_SHUTDOWN,0,0);
}

// #todo: Explain it better.
void gws_update_desktop(int fd)
{
    if (fd<0){
        return;
    }
    // 11 - #todo: We gotta work in server-side.
    gws_async_command(fd,11,0,0);
}

/*
// Se o window server entregar um evento ping,
// então respondemos com um evento pong.
// #todo: precisamos nos idntificar. Talvez nossa tid, talvez
// nosso pid, talvez a main_window ou a mesma janela
// indicada no evento.
void gws_pong(int fd);
void gws_pong(int fd)
{
    if(fd<0){
        return;
    }
    gws_async_command(fd,??,0,0);
}
*/

// Load a file using a pathname as an argument.
// #todo: Explain the return value.
int 
gws_load_path ( 
    const char *path, 
    unsigned long buffer, 
    unsigned long buffer_len )
{
    unsigned long RetValue=0;

// Parameters:
    if ((void*) path == NULL){
        goto fail;
    }
    if ( *path == 0 ){
        goto fail;
    }
    if (buffer == 0)    { goto fail; }
    if (buffer_len == 0){ goto fail; }

// #todo
// Chame a rtl e não uma syscall.
    RetValue = 
        (unsigned long) gws_system_call ( 
                            4004, 
                            (unsigned long) path, 
                            (unsigned long) buffer, 
                            (unsigned long) buffer_len );

    // Why this mask?
    return (int) (RetValue & 0xF);
    //return (int) (RetValue & 0xFFFF);
fail:
    return (int) -1;
}

// Window position.
int 
gws_change_window_position ( 
    int fd, 
    int window, 
    unsigned long x, 
    unsigned long y )
{
    int Value=0;
    int req_status = -1;

    if (fd<0)    { goto fail; }
    if (window<0){ goto fail; }

// Request
    req_status = (int) __gws_change_window_position_request(fd,window,x,y);
    if (req_status <= 0){
        goto fail;
    }
    rtl_set_file_sync ( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
    while (1){
        Value = rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        if (Value == ACTION_REPLY ) { break; }
        if (Value == ACTION_ERROR ) { goto fail; }
    };

    __gws_change_window_position_reponse(fd);

    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return 0;
fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (int) -1;
}

// Resize window
int 
gws_resize_window( 
    int fd, 
    int window, 
    unsigned long w, 
    unsigned long h )
{
    int Value=0;
    int req_status = -1;

// Parameters:
    if (fd<0)    {goto fail;}
    if (window<0){goto fail;}

// request
    req_status = (int) __gws_resize_window_request(fd,window,w,h);
    if (req_status <= 0){
        goto fail;
    }
    rtl_set_file_sync ( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// response
// Waiting to read the response.
    while (1){
        Value = rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        if (Value == ACTION_REPLY ) { break; }
        if (Value == ACTION_ERROR ) {goto fail;}
    };

    __gws_resize_window_reponse(fd);

    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return 0;
fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (int) -1;
}

// Redraw window.
// No reply
void 
gws_redraw_window (
   int fd, 
   int window, 
   unsigned long flags )
{
    unsigned long Value=0;
    int req_status = -1;

// Parameters:
    if (fd<0)    {goto fail;}
    if (window<0){goto fail;}

// #todo
// check the return values.

// Request
    req_status = (int) __gws_redraw_window_request (fd,window,flags);
    if (req_status <= 0){
        goto fail;
    }
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
    while (TRUE){
        Value = 
        (unsigned long) rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        //if (Value == ACTION_REPLY ) { break; }
        if (Value == ACTION_ERROR ) {goto done;}
        if (Value == ACTION_NULL )  {goto done;}  //no reponse. (syncronous)
    };

done:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return;
fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return;
}

// The server will return an event 
// from the its client's event queue.
// #todo
// We need to work on that function with the purpose 
// of avoinding with multiple pointers.
struct gws_event_d *gws_get_next_event(
    int fd,
    int wid,
    struct gws_event_d *event )
{
    struct gws_event_d *e;
    unsigned long Value=0;
    int req_status = -1;

// Parameters:
    if (fd<0){
        debug_print("gws_get_next_event: fd\n");
        goto fail;
    }
// #todo: 
// Check event pointer validation.
    /*
    if (wid<0){
        return NULL;
    }
    */
    if ((void*) event == NULL)
        goto fail;

// Request
    req_status = (int) __gws_get_next_event_request(fd,wid);
    if (req_status <= 0){
        goto fail;
    }
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
// This part is polling the kernel for the synchronization flag 
// into the socket file.
// #bugbug:
// This is essentially busy‑waiting,
// it burns CPU cycles and increases latency.
// Why it’s problematic?
// Latency: The client can’t proceed until the server wakes and sets the flag.
// CPU usage: The loop runs continuously, wasting cycles.
// Responsiveness: The app feels sluggish because it’s blocked in this loop.

    while (TRUE){
        Value = 
        (unsigned long) rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        if (Value == ACTION_REPLY){ break; }
        if (Value == ACTION_ERROR){
            goto fail;
        }

        // #test
        // It gives more processing time to the server to do its job.
        // rtl_yield();
    };

    e = (struct gws_event_d *) __gws_get_next_event_response(fd,event);
    if ((void*) e == NULL){
        debug_print("gws_get_next_event: fail\n");
        // #todo: goto fail;
    }

    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (struct gws_event_d *) e;  // OK

fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return NULL;
}

// The server will return the info about one given window.
struct gws_window_info_d *gws_get_window_info(
    int fd,
    int wid,
    struct gws_window_info_d *window_info ) 
{
    struct gws_window_info_d *wi;
    unsigned long Value=0;
    int req_status = -1;

// Parameters:
    if (fd<0){
        //debug_print("gws_get_window_info: fd\n");
        goto fail;
    }
    if (wid<0){
        goto fail;
    }
    if ((void*)window_info == NULL)
        goto fail;

// Request
    req_status = (int) __gws_get_window_info_request(fd,wid);
    if (req_status <= 0){
        goto fail;
    }
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
    while (TRUE){
        Value = 
        (unsigned long) rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        if (Value == ACTION_REPLY){ break; }
        if (Value == ACTION_ERROR){
            goto fail;
        }
    };

    wi = 
        (struct gws_window_info_d *) __gws_get_window_info_response( 
                                        fd, window_info );

    if ((void*) wi == NULL){
        debug_print("gws_get_window_info: fail\n");
        goto fail;
    }

    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (struct gws_window_info_d *) wi;  // OK

fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return NULL;
}

// gws_query_window:
// The server will return the info about one given window.
struct gws_window_info_d *gws_query_window(
    int fd,
    int wid,
    struct gws_window_info_d *window_info )
{

// Parameters:
    if (fd<0){
        goto fail;
    }
    if (wid<0){
        goto fail;
    }
    if ((void*) window_info == NULL){
        goto fail;
    }
// ok?
    return (struct gws_window_info_d *) gws_get_window_info(fd,wid,window_info);
fail:
    //__gws_clear_msg_buff();
    return NULL;
} 

// gws_refresh_window:
// Refresh window.
// #bugbug
// It is not working.
// The window server can not get the window number.
// no reply

void 
gws_refresh_window(int fd, wid_t wid)
{
    int value=0;
    int req_status = -1;

// Paramaters:
    if (fd<0) {goto fail;}
    if (wid<0){goto fail;}

// Request
    req_status = (int) __gws_refresh_window_request(fd,wid);
    if (req_status <= 0){
        goto fail;
    }
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
    while (TRUE){
        value = rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (value == ACTION_REPLY ) { break; }
        if (value == ACTION_ERROR ) {goto done;}
        if (value == ACTION_NULL )  {goto done;}  //no reponse. (syncronous)
    };

done:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return;
fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return;
}

int
gws_refresh_retangle ( 
    int fd,
    unsigned long left, 
    unsigned long top, 
    unsigned long width, 
    unsigned long height )
{
    int Response=0;
    int Value=0;
    int req_status=-1;

    if (fd<0){
        goto fail;
    }

// Request
    req_status = 
        (int) __gws_refresh_rectangle_request (
                (int) fd,
                (unsigned long) left, 
                (unsigned long) top,
                (unsigned long) width, 
                (unsigned long) height );

    if (req_status <= 0){
        goto fail;
    }
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
    //gws_debug_print("gws_refresh_retangle: response\n");
    while (1){
        Value = rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        if (Value == ACTION_REPLY) { break; }
        if (Value == ACTION_ERROR) { goto fail; }
        if (Value == ACTION_NULL)  { goto fail; }  //no reponse. (syncronous)
    };

// A sincronização nos diz que já temos um reply.
    Response = (int) __gws_refresh_rectangle_response(fd);  
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (int) Response;

fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (int) -1;
}

// Draw a rectangle inside a window, into the backbuffer.
int 
gws_draw_rectangle (
    int fd, 
    int wid,
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height, 
    unsigned int color,
    int fill,
    unsigned long rop )
{
    int Response=0;
    int Value=0;
    int req_status=-1;

    if (fd<0){
        goto fail;
    }
    if (wid < 0)
        goto fail;

// Request
// IN: relative values
    req_status = 
        (int) __gws_draw_rectangle_request (
                (int) fd,
                (int) wid,
                (unsigned long) x, 
                (unsigned long) y,
                (unsigned long) width, 
                (unsigned long) height,
                 (unsigned int) color,
                          (int) fill,
                (unsigned long) rop );

    if (req_status <= 0){
        goto fail;
    }
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
    //gws_debug_print("gws_refresh_retangle: response\n");
    while (1){
        Value = rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );
        //if (Value == ACTION_REQUEST){}
        if (Value == ACTION_REPLY) { break; }
        if (Value == ACTION_ERROR) { goto fail; }
        if (Value == ACTION_NULL)  { goto fail; }  //no reponse. (syncronous)
    };

// A sincronização nos diz que já temos um reply.
    Response = (int) __gws_draw_rectangle_response(fd);  
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (int) Response;

fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (int) -1;
}

// Atualiza o retângulo da surface da thread.
void 
setup_surface_retangle ( 
    unsigned long left, 
    unsigned long top, 
    unsigned long width, 
    unsigned long height )
{
    unsigned long buf[5];
    buf[0] = (unsigned long) left;
    buf[1] = (unsigned long) top;
    buf[2] = (unsigned long) (width  & 0xFFFF);
    buf[3] = (unsigned long) (height & 0xFFFF);
    buf[4] = 0;

// #todo:
// Maybe we can have more parameters here.
    sc80 ( 892, (unsigned long) &buf[0], 0, 0 );
}

void invalidate_surface_retangle(void)
{
    // #todo: Maybe we can have more parameters here.
    sc80( 893, 0, 0, 0 );
}

// Invalidate window.
// Async.
void gws_invalidate_window(int fd,int wid)
{
    if (fd<0){
        return;
    }
    if (wid<0){
        return;
    }
    // 13
    gws_async_command(fd,ASYNC_REQUEST_INVALIDATE_WINDOW_BY_WID,0,wid);
}

// Create a window given it's type
// IN:
//     fd - socket
//     type - Window type
//     status - Window status - (active, inactive)
//     state - Window state - (min, max ...)
//     windowname - Window title
//     x - Left position
//     y - Top position
//     width - Width
//     height - Height
//     parentwindow - Parent window id
//     style - Window style - (bit flags)
//     clientcolor - Color for the client area rectangle
//     color - Background color
// OUT: 
//     wid
wid_t
gws_create_window ( 
    int fd,
    unsigned long type,
    unsigned long status,
    unsigned long state,
    const char *windowname,                          
    unsigned long x,                           
    unsigned long y,
    unsigned long width,
    unsigned long height,
    int parentwindow,
    unsigned long style,
    unsigned int clientcolor,
    unsigned int color )
{
    int value=0;
    wid_t wid = -1;
    //char *Name;
    int req_status = -1;

    //gws_debug_print("gws_create_window:\n");

// Parameters:
    if (fd<0){
        goto fail;
    }
// name
    if ((void*) windowname == NULL){
        goto fail;
    }
    if (*windowname == 0)
        goto fail;

//#bugbug: parentwindow?

    //#todo
    //Um argumento passa o display usado
    //o display aponta para o socket a ser usado
    //display->fd

    //#todo
    // use more arguments.

// Local pointer

    //Name = windowname;
    //if ((void*) Name == NULL){
    //    Name = title_when_no_title;
    //}

// Request
    req_status = 
        (int) __gws_createwindow_request ( 
                fd, 
                x, y, width, height, 
                color, 
                type, 
                status,
                state,
                style, 
                parentwindow, 
                (const char *) windowname );

    if (req_status <= 0){
        goto fail;
    }
    // Set the sync
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_REQUEST );

// Response
// Waiting to read the response.
// Return the index returned by the window server.
// ??
// E se o arquivo for fechado pelo sistema?
// Ficaremos aqui para sempre?

    while (1){
        value = (int) rtl_get_file_sync( fd, SYNC_REQUEST_GET_ACTION );

        //if (value == ACTION_REQUEST){}
        if (value == ACTION_REPLY){ break; }
        if (value == ACTION_ERROR){
            goto fail;
        }
        //if (value == ACTION_NULL){ goto fail; }  // no reply
    };

// A sincronização nos diz que já temos um reply.
// Simply read the file.
    wid = (wid_t) __gws_createwindow_response(fd); 
    
// #test
// Probably this is the root window.
    if (wid == 0)
        goto fail;

    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (wid_t) wid;

fail:
    rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );
    __gws_clear_msg_buff();
    return (wid_t) -1;
}

// Wrapper
// Create application window
// IN:
//     fd - socket
//     windowname - Window title
//     x - Left position
//     y - Top position
//     width - Window width
//     height - Window height
wid_t 
gws_create_application_window(
    int fd,
    const char *windowname,
    unsigned long x, 
    unsigned long y,
    unsigned long width,
    unsigned long height )
{
    wid_t parent_wid = 0; // Root
    wid_t wid = -1;
    unsigned long type   = WT_OVERLAPPED;
    unsigned long status = WINDOW_STATUS_ACTIVE;
    unsigned long state  = WINDOW_STATE_NULL;
// style: 
// 0x0001=maximized | 0x0002=minimized | 0x0004=fullscreen | 0x0008 statusbar
    unsigned long style = 0;
    unsigned int client_color = COLOR_GRAY;
    unsigned int frame_color = COLOR_GRAY;

// Parameters:
    if (fd<0)
        goto fail;

    if ((void*) windowname == NULL)
        goto fail;
    if (*windowname == 0)
        goto fail;

// Create
    wid = 
        (wid_t) gws_create_window ( 
                fd,
                type,
                status,
                state,
                windowname,
                x, y, width, height,
                parent_wid,
                style, 
                client_color, 
                frame_color );

    return (wid_t) wid;

fail:
    return (wid_t) -1;
}

// Yield current thread.
void gws_yield(void)
{
    // #todo
    // Maybe we can have some parameters here.
    sc82(265,0,0,0);
}

// Refresh the background and yield the current thread.
void gws_refresh_yield (int fd)
{
    if (fd<0){
        return;
    }
    // #todo
    // Explain the (-4) value.
    gws_refresh_window (fd, -4);  //??: fd,window
    gws_yield();
}

// Refresh a given window and yield the current thread.
void gws_refresh_yield2 (int fd, int window)
{
    if (fd<0)    { return; }
    if (window<0){ return; }
    gws_refresh_window (fd, window);
    gws_yield();
}

void gws_yield_n_times(unsigned long n)
{
    long it=0;
    if (n == 0){
        n=1;
    }
    for (it=0; it<n; it++){
        gws_yield();
    };
}

// Create a thread
// #todo: 
// Precisamos uma função que envie mais argumentos.
// Essa será uma rotina de baixo nível para pthreads.
// Use const char
// OUT:
// Is it a pointer to the ring0 thread structure?
// #define	SYSTEMCALL_CREATETHREAD     72
void *gws_create_thread ( 
    unsigned long init_rip, 
    unsigned long init_stack, 
    char *name )
{
    debug_print ("gws_create_thread:\n");

    if (init_rip == 0){
        debug_print ("init_rip\n");
        goto fail;
    }
    if (init_stack == 0){
        debug_print ("init_stack\n");
        goto fail;
    }
    if ((void*) name == NULL){
        debug_print ("name\n");
        goto fail;
    }
    if (*name == 0){
        debug_print ("*name\n");
        goto fail;
    }

// IN: 
// service number, RIP, Stack address, name.
// SYSTEMCALL_CREATETHREAD
// OUT:
// Is it a pointer to the ring0 thread structure? Yes.
    return (void *) gws_system_call ( 
                        72,  
                        init_rip, 
                        init_stack, 
                        (unsigned long) name );
fail:
    // Message?
    return NULL;
}

// Start a thread
// Put a thread in the STANDBY state for execution for the first time.
// #ps: This is a ring0 pointer.
// SYSTEMCALL_STARTTHREAD
void gws_start_thread (void *thread)
{
    //unsigned long ret_value=0;
    
    // #define	SYSTEMCALL_STARTTHREAD  94 

    debug_print ("gws_start_thread:\n");

// Is it a pointer to the ring0 thread structure? Yes.
    if ((void*) thread == NULL){
        debug_print ("thread\n");
        return;
    }

    sc80 ( 
        94, 
        (unsigned long) thread, 
        (unsigned long) thread, 
        (unsigned long) thread );
}


// Clone the current process and execute the clone.
// #todo: Use 'const char*'.
// OUT: ??

int gws_clone_and_execute(const char *name)
{
    unsigned long Value=0;

    if ((void*) name == NULL){ 
        debug_print("gws_clone_and_execute: name\n");
        goto fail;
    }
    if ( *name == 0 ){ 
        debug_print("gws_clone_and_execute: *name\n");
        goto fail; 
    }

    // #todo
    // Ret = (int) rtl_clone_and_execute(name);

    Value = (unsigned long) sc82( 900, (unsigned long) name, 0, 0 );

// #todo
// Error message
    return (int) (Value & 0xF);
fail:
    return (int) -1;
}

// Get system metrics
unsigned long gws_get_system_metrics(int index)
{
    if (index<0){
        return 0;
    }
    return (unsigned long) rtl_get_system_metrics((int) index);
}

// Enter critical section
// close the gate
// Pega o valor do spinlock principal.
// Se deixou de ser 0 então posso entrar.
// Se ainda for 0, continuo no while.
// Depois de entrar, fecha o portão.
// TRUE = OPEN.
// FALSE = CLOSED.
// yield thread if closed.

void gws_enter_critical_section (void)
{
    unsigned long GateStatus=0;  // Closed.
// Waiting the value 1.
    while (TRUE)
    {
        // Get the gate status.
        GateStatus = (unsigned long) gws_system_call ( 226, 0, 0, 0 );
        // Enter if the gate is open.
        if (GateStatus == 1){
            goto done;
        }
    };
// Close the gate. turn FALSE.
done:
    gws_system_call ( 227, 0, 0, 0 );
    return;
}

// exit critical section
// open the gate.
void gws_exit_critical_section (void)
{
    gws_system_call( 228, 0, 0, 0 );
}

/*
//refresh raw rectangle
//refresh raw rectangle
int 
gws_refresh_rectangle(
    unsigned long left,
    unsigned long top,
    unsigned long width,
    unsigned long height);
int 
gws_refresh_rectangle(
    unsigned long left,
    unsigned long top,
    unsigned long width,
    unsigned long height)
{

   //todo
   //call request function (it uses 2021 service)
   //call response function
   return -1;
}
*/

// constructor
// Create the structure, given only a type.
/*
int gws_window ( int fd, int type );
int gws_window ( int fd, int type )
{
    int wid;
    wid = gws_create_window_socket (client_fd,
        WT_SIMPLE,1,1,"Browser",
        40, 40, 640, 480,
        0,0,COLOR_GRAY, COLOR_GRAY);

    return wid;
}
*/

// Create menu and return a pointer to a menu structure.
// This a good thing when 
// creating a window manager as a client application.
// The synchronization is made when we call gws_create_window.
//
// Main window    → WT_OVERLAPPED (grandparent, top‑level app window)
// Menu container → WT_SIMPLE (parent, lightweight grouping box)
// Menu item      → WT_BUTTON (child, the actual clickable element)

struct gws_menu_d *gws_create_menu (
    int fd,
    int parent,
    int highlight,
    int count,
    unsigned long x,
    unsigned long y,
    unsigned long width,
    unsigned long height,
    unsigned int color )
{
    struct gws_menu_d  *menu;
    int window=0;

    if (fd<0){
        debug_print("gws_create_menu: fd\n");
        goto fail;
    }

// #todo: Check parent validation
    if (parent<0){
    }

// #todo: 'count' limits.

// Menu
    menu = (struct gws_menu_d *) gws_malloc( sizeof(struct gws_menu_d) );
    if ((void *) menu == NULL){
        debug_print("gws_create_menu: [FAIL] menu\n");
        goto fail;
    }
// Offset related to the window
    menu->x = x;
    menu->y = y;
// Dimensions
    menu->width  = width;
    menu->height = height;
    menu->color = (unsigned int) color;
// ??
// Are we selection am item
    menu->highlight = highlight;
// Number of itens.
    menu->itens_count = count;

// Create menu window

    window = 
        (int) gws_create_window ( 
                fd,
                WT_SIMPLE, 1, 1, "Menu",
                menu->x,  //Deslocamento em relação a janela mãe. 
                menu->y,  //Deslocamento em relação a janela mãe. 
                width, 
                height,
                parent, 
                WS_MENU, 
                color, 
                color );

    if (window <= 0)
    {
        debug_print("gws_create_menu: [FAIL] window\n");
        //gws_free(menu);
        menu->window = 0;  //#bugbug !!!!
        goto fail;
    }

// Saving 
// #bugbug
    menu->window = (int) window;
    menu->parent = (int) parent;
// Return the pointer
    return (struct gws_menu_d *) menu;
fail:
    return NULL;
}

// Create a menu item for a given valid menu.
// This a good thing when 
// creating a window manager as a client application.
// The synchronization is made when we call gws_create_window.
struct gws_menu_item_d *gws_create_menu_item (
    int fd,
    const char *label,
    int id,
    struct gws_menu_d *menu)
{
    struct gws_menu_item_d  *item;
    int window=0;    //menu item window

    if (fd<0){
        goto fail;
    }
    if ((void*)label == NULL)
        goto fail;
    if ((void *) menu == NULL){
        goto fail;
    }

// Create menu item
    size_t Size = sizeof(struct gws_menu_item_d);
    item = (struct gws_menu_item_d *) gws_malloc(Size);
    if ((void *) item == NULL){
        goto fail;
    }

// ID
// Provisório

    if ( id > 5 || 
         id > menu->itens_count )
    {
        goto fail;
    }
    item->id = id;

    item->width  = (menu->width -8);
    item->height = (menu->height / menu->itens_count);
    item->x = 4;
    item->y = (item->height*id);
    
    //item->color = COLOR_GRAY;

// Create a window for a menu item.
// The item is a window, it's type is a button,
// and the style can be a menuitem. #todo

    if (menu->window > 0)
    {
        window = 
            (int) gws_create_window ( 
                    fd,
                    WT_BUTTON, 1, 1, label,
                    item->x, 
                    item->y, 
                    item->width, 
                    item->height,
                    menu->window,  // #bugbug 
                    WS_MENUITEM, 
                    COLOR_GRAY, 
                    COLOR_GRAY );

        //debug
        //gws_draw_char (
            //fd, 
             //menu->window, // #bugbug
              //0,
              //0,
              //COLOR_RED,
              //'x');

        item->window = window;
    }

// Return the pointer fot the menu item.
    return (struct gws_menu_item_d *) item;
fail:
    return NULL;
}

// Expand a byte all over the long.
// #todo: This is valid only for 32bit 'unsigned int'
// We need to create another one for 8bytes long.
unsigned int gws_explode_byte_32(unsigned char data)
{
    return (unsigned int) (data << 24 | data << 16 | data << 8 | data);
}

// Create empty file.
int gws_create_empty_file(const char *file_name)
{

// #todo
// Use rtl, not a systemcall.

    unsigned long Value=0;

// name
    if ((void*) file_name == NULL){
        goto fail;
    }
    if ( *file_name == 0 ){
        goto fail;
    }

    Value = 
        (unsigned long) sc80 ( 
                            43, 
                            (unsigned long) file_name, 
                            0, 
                            0 );

    return (int) (Value & 0xF);
fail:
    return (int) -1;
}

// Create empty directory
int gws_create_empty_directory(const char *dir_name)
{

// #todo
// Use rtl, not a systemcall.

    unsigned long Value=0;

// name
    if ((void*) dir_name == NULL){
        debug_print("gws_create_empty_directory: [FAIL] dir_name\n");
        goto fail;
    }
    if ( *dir_name == 0 ){
        debug_print("gws_create_empty_directory: [FAIL] *dir_name\n");
        goto fail;
    }

// #todo
// Quais são os valores de retorno.
// TRUE or FALSE ?

    Value = 
        (unsigned long) sc80 ( 
                            44, 
                            (unsigned long) dir_name, 
                            0, 
                            0 );

    return (int) (Value & 0xF);
fail:
    return (int) -1;
}

// Destroy overlapped window.
// (Application window).
// #? Or it also destroy any kind of window?
void gws_destroy_window(int fd, wid_t wid)
{
    if (fd<0){
        return;
    }
    if (wid<0){
        return;
    }
// IN: fd, request, sub-request, data.
// 90
    gws_async_command( fd, ASYNC_REQUEST_DESTROY_WINDOW, 0, wid );
}

void gws_set_active(int fd, wid_t wid)
{
    if (fd<0) { return; }
    if (wid<0){ return; }
// IN: fd, request, sub-request, data.
// 15
    gws_async_command( fd, ASYNC_REQUEST_SET_ACTIVE_WINDOW_BY_WID, 0, wid );
}

// Set focus
// async request.
void gws_set_focus(int fd, wid_t wid)
{
    if (fd<0) { return; }
    if (wid<0){ return; }
// IN: fd, request, sub-request, data.
// 9
    gws_async_command( fd, ASYNC_REQUEST_SET_FOCUS_BY_WID, 0, wid );
}

// Clear the window
// Repaint it using the default background color.
// Only valid for WT_SIMPLE.
// async request.
void gws_clear_window(int fd, wid_t wid)
{
    if (fd<0) { return; }
    if (wid<0){ return; }
// IN: fd, request, sub-request, data.
// 14
    gws_async_command( fd, ASYNC_REQUEST_CLEAR_WINDOW_BY_WID, 0, wid );
}

// witch_side: 1=top, 2=right, 3=bottom, 4=left
void gws_dock_window(int fd, wid_t wid, int witch_side)
{
    if (fd<0) { return; }
    if (wid<0){ return; }
// IN: fd, request, sub-request, data.
// witch_side: 1=top, 2=right, 3=bottom, 4=left
// 92
    gws_async_command( fd, ASYNC_REQUEST_DOCK_WINDOW, witch_side, wid );
}

// witch_side: 1=top, 2=right, 3=bottom, 4=left
void gws_dock_active_window(int fd, int witch_side)
{
    if (fd<0) { return; }
    //if (witch_side<0){ return; }
// IN: fd, request, sub-request, data.
// witch_side: 1=top, 2=right, 3=bottom, 4=left
// 93
    gws_async_command( fd, ASYNC_REQUEST_DOCK_ACTIVE_WINDOW, witch_side, 0 );
}

void
gws_post_request ( 
    int fd, 
    unsigned long request,
    unsigned long sub_request,
    unsigned long data )
{
    gws_async_command ( fd, request, sub_request, data ); 
}

// #test
// No response
// Sending the wm's pid to the ds.
// Don't trust in this method. There is no response.
// We can use this to broadcast.

void gws_send_wm_magic(int fd, int pid)
{
    if (fd<0) { return; }
    if (pid<0){ return; }

// #todo: Not implemented yet in server side.
// 7
    gws_async_command(fd, 7, 0, pid);
}


void gws_time_to_quit(struct gws_display_d *display)
{
    if ((void*) display == NULL)
        return;
    if (display->magic != 1234)
        return;

    display->running = FALSE;
};


// gws_open_display:
// + (1) Create the display structure.
// + (2) Create the socket file.
// + (3) Connect to the window server.
// IN: #todo: Explain it better.
// hostname:number.screen_number
// #todo
// It opens a display device ... 
// A device to control the screen access.
// 
struct gws_display_d *gws_open_display(const char *display_name)
{
    struct gws_display_d *Display;
    int DisplayID = 0; //?
    int client_fd = -1;

// ---------------------------------
// For the sockaddr_in structure, the right byte order 
// is always network byte order (big‑endian) for 
// both the IP address and the port. 

    struct sockaddr_in  addr_in;
    addr_in.sin_family = AF_INET;

// --------------------
// ip:
    // Packs four octets into a single 32‑bit integer in host order.
    unsigned int ip_host_order = __IP_HOST_BYTE_ORDER(127,0,0,1);  // → 0x7F000001
    // Converts a 32‑bit integer from host byte order to network byte order (big‑endian).
    addr_in.sin_addr.s_addr = htonl(ip_host_order);

// --------------------
// port:
    // Converting from host order to network order and sending it to the kernel.
    addr_in.sin_port = htons(__PORTS_DISPLAY_SERVER);  // e.g. 4040


    int addrlen=0;
    addrlen = sizeof(addr_in);
// ---------------------------------

// #todo
// Open the display device
// and set the fd for the device for future 
// display configurations.
    // Display->_device_fd = ?

    if ((void*) display_name == NULL){
        printf ("gws_open_display: display_name\n");
        goto fail;
    }
    if (*display_name == 0){
        printf ("gws_open_display: *display_name\n");
        goto fail;
    }

// (1) Create the display structure

    Display = 
        (struct gws_display_d *) gws_malloc( sizeof(struct gws_display_d) );

    if ((void*) Display == NULL){
        printf("gws_open_display: Couldn't create display\n");
        goto fail;
    }
    memset(Display, 0, sizeof(struct gws_display_d));

    // #todo: The display name

// (2) Create the socket file
    //client_fd = socket( AF_INET, SOCK_STREAM, 0 );
    client_fd = (int) socket(AF_INET, SOCK_RAW, 0);
    if (client_fd < 0){
       printf ("gws_open_display: Couldn't create socket\n");
       goto fail;
    }
// Network socket
    // Display->fd = (int) client_fd;  // Client
    Display->connected = FALSE;

    Display->lock = FALSE;
    // ...

// (3) Connect to the display server
    while (TRUE)
    {
        if (connect (client_fd, (void *) &addr_in, addrlen ) < 0){
            gws_debug_print("gws_open_display: Connection Failed\n");
            printf         ("gws_open_display: Connection Failed\n");

        } else {
            // printf ("gws_open_display: Connected\n");
            break;  // Connected
        };
    };

    Display->connected = TRUE;
    Display->fd = (int) client_fd;  // Client

//
// Screens
//

// #todo: 
// This is a work in progress.
    Display->default_screen = 0;  // Current screen.
    Display->nscreens = 1;  // Number of screens.
    Display->screens = NULL;  // Screen list.

// ID
    Display->id = (int) DisplayID; // #todo

// Not running yet.
// The application sets this flag 
// when the server enters in a llop for requests.

    Display->running = FALSE;

    // Display->

// Flags
    Display->used = TRUE;
    Display->magic = 1234;
// Current display
    gws_set_current_display(Display);

    Display->next = NULL;  // Navigation

    __gws_clear_msg_buff();
    //rtl_set_file_sync( fd, SYNC_REQUEST_SET_ACTION, ACTION_NULL );

    // printf("gws_open_display: done\n");

// Return the display structure pointer
    return (struct gws_display_d *) Display;

fail:
    return NULL;
}

void gws_close_display(struct gws_display_d *display)
{
    // #todo
 
// Parameter
    if ((void*) display == NULL){
        gws_debug_print("gws_close_display: display\n");
        return;
    }
    if (display->used != TRUE)
        return;
    if (display->magic != 1234)
        return;

    display->connected = FALSE;
    display->running = FALSE;
    //display->lock=0;
    // ...

// #todo:
// Maybe, destroy the screen structure.
// ...

// Show display name
    if ((void*) display->display_name != NULL)
    {
        // #bugbug: string size?
        printf("Closing the %s display\n", display->display_name);
    }

// #todo
// Close network socket for this application.
    // close(display->fd);

// ...

// Invalidate structure.
    display->used = FALSE;
    display->magic = 0;
    display = NULL;
}

// Change the current display for this library.
int gws_set_current_display(struct gws_display_d *display)
{
    if ((void*) display == NULL){
        goto fail;
    }
    if (display->used != TRUE || display->magic != 1234)
    {
        goto fail;
    }
    libgws_disp = (struct gws_display_d *) display;
    return 0;

fail:
    return (int) -1;
}

struct gws_display_d *gws_get_current_display(void)
{
    if ((void*) libgws_disp == NULL)
        return NULL;
    if (libgws_disp->used != TRUE)
        return NULL;
    if (libgws_disp->magic != 1234){
        return NULL;
    }
    return (struct gws_display_d *) libgws_disp;
}

void gws_display_exit(struct gws_display_d *display)
{
    if ((void*) display == NULL){
        return;
    }
    if (display->magic != 1234){
        return;
    }
    display->running = FALSE;
}

/*
  // #todo
  // Send some pending requests.
void gws_flush_display ( struct gws_display_d *display );
void gws_flush_display ( struct gws_display_d *display )
{
}
*/

//test
struct gws_display_d *__ApplicationDisplay;
static int __ApplicationFD = -1;

int application_start(void)
{
// #todo: Explain this routine.
// + Open display.

    struct gws_display_d *Display;

// ============================
// Open display
// IN: hostname:number.screen_number

    Display = (struct gws_display_d *) gws_open_display("display:name.0");
    if ((void*) Display == NULL){
        debug_print ("application_start: Couldn't open display\n");
        printf      ("application_start: Couldn't open display\n");
        goto fail;
    }
    if (Display->fd <= 0){
        debug_print ("application_start: bad Display->fd\n");
        printf      ("application_start: bad Display->fd\n");
        goto fail;
    }
    __ApplicationDisplay = (struct gws_display_d *) Display;
    __ApplicationFD = (int) Display->fd;

// Return the socket for a
// connected client application

    //return (int) Display->fd;
    return (int) __ApplicationFD;

fail:
    __ApplicationDisplay = NULL;
    __ApplicationFD = -1;
    exit(1);
    return (int) -1;
}

// #todo: gws_application_end()
void application_end(void)
{
    // #todo
    // Close the current display.
    exit(0);
}

int gws_enable_input_method(int method)
{
    if (method<0){
        goto fail;
    }

    switch (method){
    // Event queue in the current thread.
    case 1:
        gws_debug_print ("gws_enable_input_method: [1]\n");
        rtl_focus_on_this_thread();
        return 0;
        break;
    // ...
    default:
        gws_debug_print ("gws_enable_input_method: Invalid method\n");
        break;
    };

fail:
    return (int) -1;
}

// Default procedure.
// Used by client-side GUI applications.
int 
gws_default_procedure (
    int fd, 
    int window, 
    int msg, 
    unsigned long long1, 
    unsigned long long2 )
{
    //gws_debug_print ("gws_default_procedure:\n");

    if (fd < 0){
        goto fail;
    }
    if (msg < 0){
        goto fail;
    }

// Messages
// Vamos mandar para o servidor algumas
// mensagens que interessam ao window manager 
// dentro do window server.
// #todo
// Algumas chamadas de sistema podem ficar aqui,
// como client shutdown e coisas do tipo.
// Some menu stuff?
// Changes in the title bar... new text... redraw the bar.
// + close window.
// + F1: caso o aplicativo n~ao interceptou f1, mostraremos ajuda.
// foco na janela ou ativar.
// window position, window size.
// Set cursor. (that text cursor.)
// show window. (refresh)
// sysmenu, control menu
// copy global data.
// Change UI state.
    
    switch (msg){

    case MSG_SETFOCUS:
        return 0;
        break;

    // Force exit.
    // We can call a routine to release the resources
    // allocated by the initializers in crt0 or library.
    // Ex: close display, etc.
    case MSG_CLOSE:
        if (long1 != 0)
        {
            //rtl_exit()
            //crt0_exit()
            exit(0);
        }
        return 0;
        break;

    // #bugbug
    // Nesse caso podemos ter duplicidade de tratamento,
    // com o aplicativo fazendo um tratamento antes desse.
    case MSG_SYSKEYDOWN:
        switch (long1){
            case VK_F1:
                return 0;
                break;
            case VK_F12:
                return 0;
                break;
        };
        break;
        
        
    // Essa mensagem foi enviada pelo kernel.
    //case 11316:
        //printf("gsw_default_procedure: 11316\n");
        //exit(0);
        //gws_async_command(fd,8,1,1);
        //break;
    
    default:
        // printf("gsw_default_procedure: msg={%d}\n",msg);
        break;
    };
    
    // ...

    return 0;
fail:
    return (int) -1;
}

// ======================================================
// gws_dialog_box()
// Create and show a modal dialog box with buttons.
//
// Parameters:
//   fd        - Connection to the display server.
//   parent    - Parent window ID (the app window).
//   string    - Text to display inside the dialog.
//   type      - Dialog type (YESNO, OKCANCEL, etc.).
//
// Flow:
//   1. Build a request packet with GWS_DialogBox code.
//   2. Send it to the display server.
//   3. The server creates a new window styled as a dialog box.
//   4. The server draws the box with the given text and buttons.
//   5. The user clicks a button (YES/NO).
//   6. The server sends back a reply with the result:
//        - 1 for YES
//        - 0 for NO
//   7. The client can act based on the return value.
//
// Return:
//   Integer result depending on which button was pressed.
// ======================================================

int gws_dialog_box(int fd, int parent_wid, const char *message, int type)
{
    int dialog_wid = -1;
    int btn1_wid = -1;
    int btn2_wid = -1;
    int message_wid = -1;
    int result = -1;

    unsigned int bg_color  = COLOR_GRAY;
    unsigned int btn1_color = COLOR_BLUE;
    unsigned int btn2_color = COLOR_RED;
    const char *prefix     = "";

    int Type = type;
    int __pw_wid = parent_wid;
    int fInvalidParentWindow = FALSE;
    int fClose = FALSE;

    unsigned long dialog_l = 0;
    unsigned long dialog_t = 0;
    unsigned long dialog_w = 0;
    unsigned long dialog_h = 0;
    unsigned long screen_w = gws_get_system_metrics(1);
    unsigned long screen_h = gws_get_system_metrics(2);

// Desired dialog size 

    dialog_w = 240; 
    dialog_h = 120; 
    // Center coordinates 
    dialog_l = (screen_w - dialog_w) / 2; 
    dialog_t = (screen_h - dialog_h) / 2;

// Parameters validation
// Make sure we don't proceed with invalid inputs.
    if (fd < 0)
        return -1;   // Invalid socket descriptor: can't talk to the server.

    if (parent_wid <= 0)
    {
        __pw_wid = -1;
        fInvalidParentWindow = TRUE;
    }

    if ((void*) message == NULL)
        return -1;   // Null pointer: no message string provided.

    if (*message == 0)
        return -1;   // Empty string: nothing to display in the box.

    if (type < 0)
        return -1;   // Invalid type: must be one of MSGBOX_INFO, MSGBOX_WARNING, MSGBOX_ERROR.


// Choose style and prefix based on type
    switch (type) {
    case DIALOG_YESNO:
        bg_color   = COLOR_LIGHTBLUE;
        btn1_color = COLOR_GREEN;
        btn2_color = COLOR_RED;
        prefix     = "[QUESTION] ";
        break;
    case DIALOG_OK:
        bg_color   = COLOR_GREEN;
        btn1_color = COLOR_BLUE;
        prefix     = "[CONFIRM] ";
        break;
    case DIALOG_OKCANCEL:
        bg_color   = COLOR_YELLOW;
        btn1_color = COLOR_BLUE;
        btn2_color = COLOR_RED;
        prefix     = "[PROMPT] ";
        break;
    default:
        Type = DIALOG_YESNO;
        bg_color   = COLOR_LIGHTBLUE;
        btn1_color = COLOR_GREEN;
        btn2_color = COLOR_RED;
        prefix     = "[QUESTION] ";
        break;
    }

//
// Create parent window if its needed
//

// If no parent window is provided, create a small application window
// in the top-left corner of the screen to serve as the parent.
    if (fInvalidParentWindow == TRUE) 
    {
        __pw_wid = (int) gws_create_window(
            fd,
            WT_OVERLAPPED,             // simple overlapped window
            WINDOW_STATUS_ACTIVE,
            WINDOW_STATE_NULL,
            "DBOX",                    // title
            10, 10, 160, 120,          // x, y, width, height
            0,                         // no parent
            0x0000,                    // style
            COLOR_WINDOW,              // background
            COLOR_WINDOW               // border
        );

        if (__pw_wid < 0) {
            //printf("gws_message_box: failed to create stub parent window\n");
            return -1;
        }
    }

// Create simple container
    dialog_wid = (int) gws_create_window(
        fd,
        WT_SIMPLE,
        WINDOW_STATUS_ACTIVE,
        WINDOW_STATE_NULL,
        "DialogBox",
        dialog_l, dialog_t, dialog_w, dialog_h,
        __pw_wid,
        0,
        bg_color,
        COLOR_WHITE
    );

    if (dialog_wid < 0)
        return -1;

    // Optional message label
    if (message != NULL) {
        message_wid = gws_create_window(
            fd,
            WT_EDITBOX, WINDOW_STATUS_ACTIVE, WINDOW_STATE_NULL,
            message,
            20, 20, 200, 20,
            dialog_wid,
            0,
            COLOR_WHITE,
            COLOR_WHITE
        );

        // Build prefix + message safely
        char buffer[256];
        memset(buffer, 0, sizeof(buffer));
        strcat(buffer, prefix);
        strcat(buffer, message);

        gws_draw_text(fd, message_wid, 4, 4, COLOR_BLACK, buffer);
    }

// Create buttons depending on type
    switch (type) {
    case DIALOG_YESNO:
        btn1_wid = gws_create_window(fd, WT_BUTTON, WINDOW_STATUS_ACTIVE, WINDOW_STATE_NULL,
                                     "Yes", 30, 60, 70, 30,
                                     dialog_wid, 0, btn1_color, COLOR_WHITE);
        btn2_wid = gws_create_window(fd, WT_BUTTON, WINDOW_STATUS_ACTIVE, WINDOW_STATE_NULL,
                                     "No", 130, 60, 70, 30,
                                     dialog_wid, 0, btn2_color, COLOR_WHITE);
        break;

    case DIALOG_OK:
        btn1_wid = gws_create_window(fd, WT_BUTTON, WINDOW_STATUS_ACTIVE, WINDOW_STATE_NULL,
                                     "OK", 85, 60, 70, 30,
                                     dialog_wid, 0, btn1_color, COLOR_WHITE);
        break;

    case DIALOG_OKCANCEL:
        btn1_wid = gws_create_window(fd, WT_BUTTON, WINDOW_STATUS_ACTIVE, WINDOW_STATE_NULL,
                                     "OK", 30, 60, 70, 30,
                                     dialog_wid, 0, btn1_color, COLOR_WHITE);
        btn2_wid = gws_create_window(fd, WT_BUTTON, WINDOW_STATUS_ACTIVE, WINDOW_STATE_NULL,
                                     "Cancel", 130, 60, 70, 30,
                                     dialog_wid, 0, btn2_color, COLOR_WHITE);
        break;
    }

    gws_refresh_window(fd, dialog_wid);

// Event loop: wait until a button is clicked
// #todo: Add keyboard shortcuts (Enter/Esc) to close the dialog 
// without a mouse click.
    struct gws_event_d Le;
    struct gws_event_d *e;

    while (1) 
    {
        e = (struct gws_event_d *) gws_get_next_event(fd, __pw_wid, &Le);
        if (e == NULL) continue;

        if (e->type == GWS_MouseClicked) 
        {
            if ((int) e->long1 == btn1_wid) {
                result = 1; // YES or OK
                break;
            }
            if (btn2_wid > 0 && (int) e->long1 == btn2_wid) {
                result = 0; // NO or Cancel
                break;
            }
        }

        if (e->type == MSG_CLOSE) { 
            result = -1; 
            fClose = TRUE; 
            break; 
        }

        // Enter?
    };

// Destroy all windows before returning

    if (message_wid > 0) 
        gws_destroy_window(fd, message_wid);
    if (btn1_wid > 0) 
        gws_destroy_window(fd, btn1_wid);
    if (btn2_wid > 0) 
        gws_destroy_window(fd, btn2_wid);
    if (dialog_wid > 0) 
        gws_destroy_window(fd, dialog_wid);

    // If the parent was auto-created by the API, destroy it too
    if (fInvalidParentWindow == TRUE)
    {
        if (__pw_wid > 0)
            gws_destroy_window(fd, __pw_wid);
    }

    gws_update_desktop(fd);

    if (fClose == TRUE){
        if (fInvalidParentWindow == TRUE)
            exit(0);
    }

// Get the result
    return (int) result;
}

// ======================================================
// gws_message_box()
// Create and show a modal message box.
//
// Parameters:
//   fd        - Connection to the display server.
//   parent    - Parent window ID (the app window).
//   string    - Text to display inside the box.
//   type      - Style/type of message box (INFO, WARNING, ERROR).
//
// Flow:
//   1. Build a request packet with GWS_MessageBox code.
//   2. Send it to the display server.
//   3. The server creates a new window styled as a message box.
//   4. The server draws the box with the given text and an "OK" button.
//   5. The client enters a modal loop waiting for events.
//   6. When the user clicks the "OK" button, the event loop detects
//      the button's window ID and sets result = 1.
//   7. The loop breaks and the function returns.
//
// Return:
//   Integer result:
//     - 1 → User acknowledged the box (clicked "OK").
//     - -1 → Error creating or handling the box.
//   (Unlike dialog boxes with multiple choices, the message box
//    only has one outcome: "OK".)
// ======================================================

int gws_message_box(int fd, int parent_wid, const char *message, int type)
{
    int dialog_wid   = -1;
    int message_wid  = -1;
    int btn_wid      = -1;
    int result       = -1;

    unsigned int bg_color = COLOR_GRAY;
    unsigned int btn_color = COLOR_BLUE;
    const char *prefix     = "";

    int Type = type;
    int __pw_wid = parent_wid;
    int fInvalidParentWindow = FALSE;
    int fClose = FALSE;

    unsigned long dialog_l = 0;
    unsigned long dialog_t = 0;
    unsigned long dialog_w = 0;
    unsigned long dialog_h = 0;
    unsigned long screen_w = gws_get_system_metrics(1);
    unsigned long screen_h = gws_get_system_metrics(2);

// Desired dialog size 

    dialog_w = 240; 
    dialog_h = 120; 
    // Center coordinates 
    dialog_l = (screen_w - dialog_w) / 2; 
    dialog_t = (screen_h - dialog_h) / 2;

// Parameters validation
// Make sure we don't proceed with invalid inputs.
    if (fd < 0)
        return -1;   // Invalid socket descriptor: can't talk to the server.

    if (parent_wid <= 0)
    {
        __pw_wid = -1;
        fInvalidParentWindow = TRUE;
    }

    if ((void*) message == NULL)
        return -1;   // Null pointer: no message string provided.

    if (*message == 0)
        return -1;   // Empty string: nothing to display in the box.

    if (type < 0)
        return -1;   // Invalid type: must be one of MSGBOX_INFO, MSGBOX_WARNING, MSGBOX_ERROR.


// Choose style based on type
    switch (type) {
    case MSGBOX_INFO:
        bg_color = COLOR_LIGHTBLUE;
        btn_color = COLOR_BLUE;
        prefix    = "[INFO] ";
        break;
    case MSGBOX_WARNING:
        bg_color = COLOR_YELLOW;
        btn_color = COLOR_ORANGE;
        prefix    = "[WARNING] ";
        break;
    case MSGBOX_ERROR:
        bg_color = COLOR_RED;
        btn_color = COLOR_DARKRED;
        prefix    = "[ERROR] ";
        break;
    case MSGBOX_SUCCESS:
        bg_color = COLOR_GREEN;
        btn_color = COLOR_DARKGREEN;
        prefix    = "[SUCCESS] ";
        break;
    default:
        Type = MSGBOX_INFO;
        bg_color = COLOR_LIGHTBLUE;
        btn_color = COLOR_BLUE;
        prefix    = "[INFO] ";
        break;
    }

//
// Create parent window if its needed
//

// If no parent window is provided, create a small application window
// in the top-left corner of the screen to serve as the parent.
    if (fInvalidParentWindow == TRUE) 
    {
        __pw_wid = (int) gws_create_window(
            fd,
            WT_OVERLAPPED,             // simple overlapped window
            WINDOW_STATUS_ACTIVE,
            WINDOW_STATE_NULL,
            "MBOX",                    // title
            10, 10, 160, 120,          // x, y, width, height
            0,                         // no parent
            0x0000,                    // style
            COLOR_WINDOW,              // background
            COLOR_WINDOW               // border
        );

        if (__pw_wid < 0) {
            //printf("gws_message_box: failed to create stub parent window\n");
            return -1;
        }
    }

    // Create simple container
    dialog_wid = (int) gws_create_window(
        fd,
        WT_SIMPLE,
        WINDOW_STATUS_ACTIVE,
        WINDOW_STATE_NULL,
        "MessageBox",
        dialog_l, dialog_t, dialog_w, dialog_h,
        __pw_wid,
        0,
        bg_color,
        COLOR_WHITE );

    if (dialog_wid < 0)
        return -1;

// Message label
    if (message != NULL) {
        message_wid = (int) gws_create_window(
            fd,
            WT_EDITBOX, WINDOW_STATUS_ACTIVE, WINDOW_STATE_NULL,
            message,
            20, 20, 200, 20,
            dialog_wid,
            0,
            COLOR_WHITE,
            COLOR_WHITE
        );

        // Draw prefix + message
        char buffer[256];
        memset(buffer,0,256);
        strcat(buffer,prefix);
        strcat(buffer,message);

        gws_draw_text(fd, message_wid, 4, 4, COLOR_BLACK, buffer);
    }

    // OK button
    btn_wid = (int) gws_create_window(
        fd, WT_BUTTON, WINDOW_STATUS_ACTIVE, WINDOW_STATE_NULL,
        "OK", 85, 60, 70, 30,
        dialog_wid, 0, btn_color, COLOR_WHITE
    );

    gws_refresh_window(fd, dialog_wid);

// Event loop: wait until OK is clicked
// #todo: Add keyboard shortcuts (Enter/Esc) to close the dialog 
// without a mouse click.

    struct gws_event_d Le;
    struct gws_event_d *e;
    while (1) 
    {
        e = (struct gws_event_d *) gws_get_next_event(fd, __pw_wid, &Le);
        //if (e == NULL) continue;

        if (e->type == GWS_MouseClicked)
        {
            if ((int) e->long1 == btn_wid) {
                result = 1;  // OK
                break;
            }
        }

        if (e->type == MSG_CLOSE){
            result = -1;
            fClose = TRUE;
            break;
        }

        // Enter?
    };

// Destroy all windows before returning

    if (message_wid > 0)
        gws_destroy_window(fd, message_wid);

    if (btn_wid > 0)
        gws_destroy_window(fd, btn_wid);

    if (dialog_wid > 0)
        gws_destroy_window(fd, dialog_wid);

    // If the parent was auto-created by the API, destroy it too
    if (fInvalidParentWindow == TRUE)
    {
        if (__pw_wid > 0)
            gws_destroy_window(fd, __pw_wid);
    }

    gws_update_desktop(fd);

    if (fClose == TRUE){
        if (fInvalidParentWindow == TRUE)
            exit(0);
    }

// Get the result
    return (int) result;
}


/*
// Get thread info given the widnow id.
struct gws_thread_info_d *thread_info_from_wid(int fd, int wid);
struct gws_thread_info_d *thread_info_from_wid(int fd, int wid)
{
    //#todo
    return NULL;
}
*/

// #todo: Not tested yet.
unsigned int gws_rgb(int r, int g, int b)
{
    unsigned int Color = 
        (unsigned int) (r<<16 &0xff0000)|(g<<8 &0xff00)|(b &0xff);

    return (unsigned int) Color;
}

// #todo: Not tested yet.
unsigned int gws_argb(int a, int r, int g, int b)
{
    unsigned int Color = 
        (unsigned int) (a<<24 &0xff000000)|(r<<16 &0xff0000)|(g<<8 &0xff00)|(b &0xff); 
    return (unsigned int) Color;
}

//
// End
//

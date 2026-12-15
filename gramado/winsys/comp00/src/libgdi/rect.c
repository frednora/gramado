// rect.c 
// Rectangle support.
// Created by Fred Nora.

#include "../ds.h"

//
// == private functions: prototypes ====================
//

static void *__rect_memcpy_sse2(
    void *v_dst,
    const void *v_src,
    unsigned long nbytes );

static void *__rect_memcpy32( 
    void *v_dst, 
    const void *v_src, 
    unsigned long c );

// Calling kgws in ring0.
// Using the kgws to draw the rectangle.
static void 
__draw_rectangle_via_kgws ( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height,
    unsigned int color,
    unsigned long rop_flags );

static void 
__drawrectangle0( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height, 
    unsigned int color,
    unsigned long rop_flags,
    int back_or_front );

// Calling kgws in ring0.
// Using the kgws to refresh the rectangle.
static void 
__kgws_adapter_refresh_rectangle ( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height );

// Copy a rectangle.
static void 
__refresh_rectangle0 ( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height,
    unsigned long buffer_dest,
    unsigned long buffer_src );

// ====================


// SSE2-optimized rectangle line copy.
// Copies `nbytes` bytes. Prefers 16-byte moves (movdqu).
// Safe for unaligned addresses (framebuffer offsets are rarely 16-byte aligned).
// Falls back to 8/4/1-byte moves for the tail.
// Replaces the old memcpy64 path when rectangle_pitch is a multiple of 8.
static void *__rect_memcpy_sse2(
    void *v_dst,
    const void *v_src,
    unsigned long nbytes )
{
    unsigned char *dst = (unsigned char *) v_dst;
    const unsigned char *src = (const unsigned char *) v_src;

    // Main loop – 16 bytes at a time (SSE2)
    while (nbytes >= 16) {
        __asm__ __volatile__ (
            "movdqu  (%1), %%xmm0\n\t"
            "movdqu  %%xmm0, (%0)\n\t"
            :
            : "r" (dst), "r" (src)
            : "xmm0", "memory"
        );
        dst   += 16;
        src   += 16;
        nbytes -= 16;
    }

    // Tail – 8 bytes
    if (nbytes >= 8) {
        *(unsigned long long *)dst = *(const unsigned long long *)src;
        dst   += 8;
        src   += 8;
        nbytes -= 8;
    }

    // Tail – 4 bytes
    if (nbytes >= 4) {
        *(unsigned int *)dst = *(const unsigned int *)src;
        dst   += 4;
        src   += 4;
        nbytes -= 4;
    }

    // Final bytes
    while (nbytes--) {
        *dst++ = *src++;
    }

    return v_dst;
}


// #todo
// Do not check the validation.
// We need a prefix that tell us that 
// we will no check the validation os the addresses

static void *__rect_memcpy32 ( 
    void *v_dst, 
    const void *v_src, 
    unsigned long c )
{

// Copiaremos 32bit por vez.
    unsigned int *src = (unsigned int *) v_src;
    unsigned int *dst = (unsigned int *) v_dst;
    register unsigned long Copy = c;
    //const char *src = v_src;
    //char *dst = v_dst;

// Simple, byte oriented memcpy.
    while (Copy--){
        *dst++ = *src++;
    };

    return (void *) v_dst;
}

//
// Core Rectangle Object
//


// Create a rectangle object
struct gws_rect_d *rectangleObject(void)
{
    struct gws_rect_d *rect;

    rect = (struct gws_rect_d *) malloc( sizeof(struct gws_rect_d) );
    if ((void*) rect == NULL){
        return NULL;
    }
    memset( rect, 0, sizeof(struct gws_rect_d) );

// paranoia

    rect->used = TRUE;
    rect->magic = 1234;

    rect->window = NULL;

    rect->left = 0;
    rect->top = 0;
    rect->width = 0;
    rect->height = 0;

    rect->bg_color = COLOR_BLACK;
    rect->is_filled = TRUE;
    rect->rop = 0;

    rect->dirty = FALSE;
    rect->next = NULL;

    return (struct gws_rect_d *) rect;
}

int
set_rect ( 
    struct gws_rect_d *rect, 
    unsigned long left, 
    unsigned long top,
    unsigned long width,
    unsigned long height )
{
    if ((void *) rect == NULL){
        return FALSE;
    }
    rect->left = left;
    rect->top = top;
    rect->width = width;
    rect->height = height;
    return TRUE;
}

void rect_set_left ( struct gws_rect_d *rect,  unsigned long value )
{
    if ((void *) rect == NULL){
        return;
    }
    rect->left = value;
}

void rect_set_top ( struct gws_rect_d *rect, unsigned long value )
{
    if ((void *) rect == NULL){
        return;
    }
    rect->top = value;
}

void rect_set_width ( struct gws_rect_d *rect, unsigned long value )
{
    if ((void *) rect == NULL){
        return;
    }
    rect->width = value;
}

void rect_set_height ( struct gws_rect_d *rect, unsigned long value )
{
    if ((void *) rect == NULL){
        return;
    }
    rect->height = value;
}


/*
void invalidate_rectangle( struct gws_rect_d *rect );
void invalidate_rectangle( struct gws_rect_d *rect )
{
    if ( (void*) rect == NULL ){
        return FALSE;
    }
    rect->dirty = TRUE;
}
*/

/*
int
rect_intersect(
    struct gws_rect_d *r1, 
    struct gws_rect_d *r2 );
int
rect_intersect(
    struct gws_rect_d *r1, 
    struct gws_rect_d *r2 )
{

    if ( (void *) r1 == NULL ){ return FALSE; }
    if ( (void *) r2 == NULL ){ return FALSE; }

    if ( (r1->left   < r2->right)  &&
         (r1->top    < r2->bottom) &&
         (r1->right  > r2->left)   &&
         (r1->bottom > r2->top) )
    {
        return TRUE;
    }
    return FALSE;
}
*/

/*
// Returns TRUE if the two rectangles, r1 and r2, intersect; otherwise, FALSE.
// Assumes that for every rectangle, r->left < r->right and r->top < r->bottom.
static inline int rect_intersect(const struct gws_rect_d *r1, const struct gws_rect_d *r2) 
{
    if (r1 == NULL) return FALSE;
    if (r2 == NULL) return FALSE;

    if ((r1->left   < r2->right) &&
        (r1->top    < r2->bottom) &&
        (r1->right  > r2->left)  &&
        (r1->bottom > r2->top))
    {
        return TRUE;
    }
    return FALSE;
}
*/


//
// Geometry Manipulation
//

// See: window.h
void 
inflate_rect ( 
    struct gws_rect_d *rect, 
    unsigned long cx, 
    unsigned long cy )
{
    if ((void *) rect == NULL){
        return;
    }

    rect->left   -= cx;
    rect->top    -= cy;
    rect->width  += cx;
    rect->height += cy;
}

// #todo: Explain
void 
copy_inflate_rect ( 
    struct gws_rect_d *rectDest, 
    struct gws_rect_d *rectSrc, 
    unsigned long cx, 
    unsigned long cy )
{
    if ((void*) rectDest == NULL){
        return;
    }
    if ((void*) rectSrc == NULL){
        return;
    }

// Inflate and copy
// todo: fazer isso em duas etapas.
    rectDest->left   = rectSrc->left   -= cx;
    rectDest->top    = rectSrc->top    -= cy;
    rectDest->width  = rectSrc->width  += cx;
    rectDest->height = rectSrc->height += cy;
}

// ??
// #todo: Comment what is happening here.
// Move <<<
void 
offset_rect ( 
    struct gws_rect_d *rect, 
    unsigned long cx, 
    unsigned long cy )
{
    if ((void*) rect == NULL){
        return;
    }

// offset rect
    rect->left   += cx;
    rect->top    += cy;
    rect->width  += cx;
    rect->height += cy;
}

// ??
// #todo: Comment what is happening here.
void 
copy_offset_rect ( 
    struct gws_rect_d *rectDest, 
    struct gws_rect_d *rectSrc, 
    unsigned long cx, 
    unsigned long cy )
{
    if ((void*) rectDest == NULL){
        return;
    }
    if ((void*) rectSrc == NULL){
        return;
    }

// offset and copy the rect.
    rectDest->left   = rectSrc->left   += cx;
    rectDest->top    = rectSrc->top    += cy;
    rectDest->width  = rectSrc->width  += cx;
    rectDest->height = rectSrc->height += cy;
}


//
// Validation helpers
//


// ??
// #todo: Comment what is happening here.
// Checando alguma falha nos valores.
// Devemos ajustar quando falhar?
// Talvez o termo empty nao seja o apropriado aqui,
// pois empty pode significar apenas nao pintado. not fill.
int rect_validate_size(struct gws_rect_d *rect)
{
    if ((void*) rect == NULL){
        return (int) -1;
    }

    if ((rect->width <= 0) || 
        (rect->height <= 0))
    {
        return FALSE;
    }

    return TRUE;
}

int rect_validate_size2(struct gws_rect_d *rect)
{
    if ((void*) rect == NULL){
        return (int) -1;
    }

    if ( (rect->width  <= 0 ) || 
         (rect->height <= 0 ) )
    {
        return FALSE;
    }
     
    return TRUE;
}

// If w=0 and h=0.
int is_rect_null(struct gws_rect_d *rect)
{
    if ((void*) rect == NULL){
        return (int) -1;
    }

    if (rect->width == 0 && rect->height == 0)
    {
        return TRUE;
    }

    return FALSE;
}

int is_rect_filled(struct gws_rect_d *rect)
{
    if ((void*) rect == NULL){
        return (int) -1;
    }
    if (rect->is_filled == TRUE){
        return (int) TRUE;
    }
    rect->is_filled = FALSE;

    return FALSE;
}

// ??
// #todo: Comment what is happening here.
int is_rect_dirty(struct gws_rect_d *rect)
{
    // Error!
    if ((void*) rect == NULL){
        return (int) -1;
    }
    // true
    if (rect->dirty == TRUE){
        return (int) TRUE;
    }

    //false
    return FALSE;
}

//
// Containment and Intersection
//

int 
rect_contains_vertically ( 
    struct gws_rect_d *rect,  
    unsigned long y ) 
{
    if ((void*) rect == NULL){
        return (int) -1;
    }

    unsigned long bottom = rect->top + rect->height;

    // ta dentro
    if ( y >= rect->top &&
         y <= bottom )
    {
        return TRUE;
    }

    // ta fora
    return FALSE;
}

int 
rect_contains_horizontally ( 
    struct gws_rect_d *rect,
    unsigned long x )
{
    if ((void *) rect == NULL){
        return (int) -1;
    }

    unsigned long right = rect->left + rect->width;

    // ta dentro
    if ( x >= rect->left &&
         x <= right )
    {
        return TRUE;
    }

    // ta fora
    return FALSE;
}


// Flush the rectangle into the framebuffer.
// Here we are flushing the content of a given
// dirty retangle into the frame buffer.
// We are using a flag to guide us if we realy need to refresh 
// the given rectangle.
int gwssrv_refresh_this_rect(struct gws_rect_d *rect)
{
// Flush the rectangle into the framebuffer.
// This function flushes the contents of a given dirty rectangle into the framebuffer,
// provided that it has been marked dirty. Returns 0 for success or -1 on error.

    if ((void *) rect == NULL){ 
        return (int) -1; 
    }
    // Only refresh if the rectangle is marked as dirty.
    if (rect->dirty != TRUE){ 
        return (int) -1; 
    }

    // Refresh the area
    gws_refresh_rectangle ( 
        rect->left, rect->top, rect->width, rect->height );

    // Clear the dirty flag after refresh.
    rect->dirty = FALSE;

    return 0;
}

// Flush the rectangle into the framebuffer.
// Flush the given rectangle by calling the refresh function.
// This is a higher-level wrapper, 
// which could be extended or hooked for debugging.
int flush_rectangle(struct gws_rect_d *rect)
{
    if ((void *) rect == NULL){
        return (int) -1;
    }
    return (int) gwssrv_refresh_this_rect(rect);
}

struct gws_rect_d *clientrect_from_window(struct gws_window_d *window)
{
// Get a pointer for client area's rectangle.
// #todo: 
// All the types has a client window?
// Or is it valid only for overlapped windows?

    struct gws_rect_d *rect_cw;

    if ((void*) window == NULL)
        return NULL;
    if (window->used != TRUE)
        return NULL;
    if (window->magic != 1234)
        return NULL;
    rect_cw = (struct gws_rect_d *) &window->rcClient;

    return (struct gws_rect_d *) rect_cw;
}

struct gws_rect_d *rect_from_window(struct gws_window_d *window)
{
// Get a pointer for a window's rectangle.

    struct gws_rect_d *rc_window;

    if ((void*) window == NULL)
        return NULL;
    if (window->used != TRUE)
        return NULL;
    if (window->magic != 1234)
        return NULL;
    rc_window = (struct gws_rect_d *) &window->rcWindow;

    return (struct gws_rect_d *) rc_window;
}

//======================================
// Local worker.
// Calling kgws in the kernel.
// Using the kgws to draw the rectangle.
// #todo
// At this moment, no structure ware invalidated.
// So, the caller needs to specify a rect structure,
// this way we can invalidated it.
// IN: l, t, w, h, bg color, rop flags.
static void 
__draw_rectangle_via_kgws ( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height,
    unsigned int color,
    unsigned long rop_flags )
{
    static unsigned long Buffer[6];

// Set parameters.
    Buffer[0] = (unsigned long) x;
    Buffer[1] = (unsigned long) y;
    Buffer[2] = (unsigned long) (width  & 0xFFFF);
    Buffer[3] = (unsigned long) (height & 0xFFFF);
    Buffer[4] = (unsigned long) (color & 0xFFFFFFFF);
    Buffer[5] = (unsigned long) rop_flags;


// Refresh rectangle using the kernel services

    sc80(9, (unsigned long) Buffer, 0, 0);
}

// Atualiza o retângulo da surface da thread.
void 
setup_surface_rectangle ( 
    unsigned long left, 
    unsigned long top, 
    unsigned long width, 
    unsigned long height )
{
    unsigned long Buffer[5];
    
    Buffer[0] = (unsigned long) left;
    Buffer[1] = (unsigned long) top;
    Buffer[2] = (unsigned long) (width  & 0xFFFF);
    Buffer[3] = (unsigned long) (height & 0xFFFF);
    Buffer[4] = 0; 

    sc80(892, (unsigned long) &Buffer[0], 0, 0);
}

void invalidate_surface_retangle(void)
{
    sc80(893, 0, 0, 0);
}

// ======================================
// Copy a rectangle.
// #todo
// IN:
// l, t, w, h, dst address, src address.
static void 
__refresh_rectangle0 ( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height,
    unsigned long buffer_dest,
    unsigned long buffer_src )
{

    //debug_print("refresh_rectangle: r0 :)\n");

    //void *dest       = (void *)      FRONTBUFFER_ADDRESS;
    //const void *src  = (const void*) BACKBUFFER_ADDRESS;
    void *dest       = (void *)      buffer_dest;
    const void *src  = (const void*) buffer_src;

// loop
    register unsigned int i=0;
    register unsigned int lines=0;
    unsigned int line_size=0; 
    register int count=0; 

// Screen pitch.
// screen line size in pixels * bytes per pixel.
    unsigned int screen_pitch=0;  
// Rectangle pitch
// rectangle line size in pixels * bytes per pixel.
    unsigned int rectangle_pitch=0;  
    unsigned int offset=0;
// = 3; 24bpp
    int bytes_count=0;
    int FirstLine = (int) (y & 0xFFFF);
    //int UseVSync = FALSE;
    int UseClipping = TRUE;

//==========
// dc
    //unsigned long deviceWidth  = (unsigned long) screenGetWidth();
    //unsigned long deviceHeight = (unsigned long) screenGetHeight();
// Device info.
    unsigned long deviceWidth  = (unsigned long) gws_get_device_width();
    unsigned long deviceHeight = (unsigned long) gws_get_device_height();
    if ( deviceWidth == 0 || deviceHeight == 0 )
    {
        debug_print ("refresh_rectangle: w h\n");
        //panic       ("refresh_rectangle: w h\n");
        return;
    }

//
// Internal
//
    unsigned long X = (unsigned long) (x & 0xFFFF);
    unsigned long Y = (unsigned long) (y & 0xFFFF);

    line_size = (unsigned int) (width  & 0xFFFF); 
    lines     = (unsigned int) (height & 0xFFFF);

    switch (SavedBPP){
    // (32/8)
    case 32:
        bytes_count = 4;
        break;
    // (24/8)
    case 24:
        bytes_count = 3;
        break;
    // ...
    default:
        //panic ("refresh_rectangle: SavedBPP\n");
        return;
        break;
    };

//
// Pitch
//

// Screen pitch.
// Screen line size in pixels plus bytes per pixel.
    screen_pitch = (unsigned int) (bytes_count * deviceWidth);

// Rectangle pitch.
// rectangle line size in pixels * bytes per pixel.
//(line_size * bytes_count) é o número de bytes por linha. 
    rectangle_pitch = (unsigned int) (bytes_count * line_size);

// #atenção.
//offset = (unsigned int) BUFFER_PIXEL_OFFSET( x, y );

    offset = (unsigned int) ( (Y*screen_pitch) + (bytes_count*X) );

    dest = (void *)       (dest + offset); 
    src  = (const void *) (src  + offset); 

// #bugbug
// Isso pode nos dar problemas.
// ?? Isso ainda é necessário nos dias de hoje ??

    //if ( UseVSync == TRUE){
        //vsync();
    //}

// ================================
// Se for divisível por 8.
// Copy lines
// See:'strength reduction'
// Clipping?
// Não copiamos a parte que está fora da janela do dispositivo.
// memcpy64: 8 bytes per time.

/*
    if ((rectangle_pitch % 8) == 0)
    {
        count = (rectangle_pitch >> 3);
        for (i=0; i < lines; i++){
            if (UseClipping == TRUE){
                if ( (FirstLine + i) > deviceHeight ){ break; }
            }
            memcpy64 ( (void *) dest, (const void *) src, count );
            dest += screen_pitch;
            src  += screen_pitch;
        };
        return;
    }
*/

// ================================
// Se for divisível por 8.
// Copy lines using the SSE2 worker.
// See:'strength reduction'
// Clipping?
// Não copiamos a parte que está fora da janela do dispositivo.

    if ((rectangle_pitch % 8) == 0)
    {
        for (i = 0; i < lines; i++)
        {
            if (UseClipping == TRUE)
            {
                if ((FirstLine + i) > deviceHeight)
                {
                    break;
                }
            }

            // SSE2 optimized copy (nbytes = rectangle_pitch)
            __rect_memcpy_sse2(
                (void *) dest,
                (const void *) src,
                (unsigned long) rectangle_pitch );

            dest += screen_pitch;
            src  += screen_pitch;
        }
        return;
    }

// ================================
// Se for divisível por 4.
// Esse não será usado se for divisóvel por 8.
// Mas será chamado se for menor que 8, apenas 4.
// Copy lines
// See:'strength reduction'
// Clipping?
// Não copiamos a parte que está fora da janela do dispositivo.
// memcpy32: 4 bytes per time.

    if ((rectangle_pitch % 4) == 0)
    {
        count = (rectangle_pitch >> 2);
        for (i=0; i < lines; i++){
            if (UseClipping == TRUE){
                if ( (FirstLine + i) > deviceHeight ){ break; }
            }
            memcpy32 ( (void *) dest, (const void *) src, count );
            //__rect_memcpy32 ( (void *) dest, (const void *) src, count );
            dest += screen_pitch;
            src  += screen_pitch;
        };
        return;
    }

// ================================
// Se não for divisível por 4. (slow)
// Copy lines
// Clipping?
// Não copiamos a parte que está fora da janela do dispositivo.
// memcpy: 1 byte per time.

    if ((rectangle_pitch % 4) != 0)
    {
        for (i=0; i < lines; i++){
            if (UseClipping == TRUE){
                if ( (FirstLine + i) > deviceHeight ){ break; }
            }
            memcpy ( (void *) dest, (const void *) src, rectangle_pitch );
            dest += screen_pitch; 
            src  += screen_pitch; 
        };
        return;
    }
}

// ======================================
// Copy a rectangle
// #todo
// IN:
// w, h, 
// dst l, dst t, dst address, 
// src l, src t, src address.
void 
__refresh_rectangle1 ( 
    unsigned long width,    // common
    unsigned long height,   // common
    unsigned long dst_x,        // dst stuff
    unsigned long dst_y,        // dst stuff
    unsigned long buffer_dest,  // dst stuff
    unsigned long src_x,        // src stuff
    unsigned long src_y,        // src stuff
    unsigned long buffer_src )  // src stuff
{

    //debug_print("refresh_rectangle: r0 :)\n");

    //void *dest       = (void *)      FRONTBUFFER_ADDRESS;
    //const void *src  = (const void*) BACKBUFFER_ADDRESS;
    void *dest       = (void *)      buffer_dest;
    const void *src  = (const void*) buffer_src;

// loop
    register unsigned int i=0;
    register unsigned int lines=0;
    unsigned int line_size=0; 
    register int count=0; 

// Screen pitch.
// screen line size in pixels * bytes per pixel.
    unsigned int screen_pitch=0;  
// Rectangle pitch
// rectangle line size in pixels * bytes per pixel.
    unsigned int rectangle_pitch=0;  

    unsigned int src_offset=0;
    unsigned int dst_offset=0;

// = 3; 24bpp
    int bytes_count=0;

// First line for both
    int dstFirstLine = (int) (dst_y & 0xFFFF);
    int srcFirstLine = (int) (src_y & 0xFFFF);

    //int UseVSync = FALSE;
    int UseClipping = TRUE;

//==========
// dc
    //unsigned long deviceWidth  = (unsigned long) screenGetWidth();
    //unsigned long deviceHeight = (unsigned long) screenGetHeight();

    // Device info
    // #todo:
    // If it is doing a syscall we need to change it. (slow)
    unsigned long deviceWidth  = (unsigned long) gws_get_device_width();
    unsigned long deviceHeight = (unsigned long) gws_get_device_height();
    if ( deviceWidth == 0 || deviceHeight == 0 )
    {
        debug_print ("refresh_rectangle: w h\n");
        //panic       ("refresh_rectangle: w h\n");
        return;
    }

//
// Internal
//

    unsigned long dstX = (unsigned long) (dst_x & 0xFFFF);
    unsigned long srcX = (unsigned long) (src_x & 0xFFFF);

    unsigned long dstY = (unsigned long) (dst_y & 0xFFFF);
    unsigned long srcY = (unsigned long) (src_y & 0xFFFF);

// both
    line_size = (unsigned int) (width  & 0xFFFF); 
    lines     = (unsigned int) (height & 0xFFFF);

    switch (SavedBPP){
    // (32/8)
    case 32:
        bytes_count = 4;
        break;
    // (24/8)
    case 24:
        bytes_count = 3;
        break;
    // ...
    default:
        //panic ("refresh_rectangle: SavedBPP\n");
        return;
        break;
    };

//
// Pitch
//

// Screen pitch.
// Screen line size in pixels plus bytes per pixel.
    screen_pitch = (unsigned int) (bytes_count * deviceWidth);

// both
// Rectangle pitch.
// rectangle line size in pixels * bytes per pixel.
//(line_size * bytes_count) é o número de bytes por linha. 
    rectangle_pitch = (unsigned int) (bytes_count * line_size);

// #atenção.
//offset = (unsigned int) BUFFER_PIXEL_OFFSET( x, y );

    dst_offset = (unsigned int) ( (dstY*screen_pitch) + (bytes_count*dstX) );
    src_offset = (unsigned int) ( (srcY*screen_pitch) + (bytes_count*srcX) );

    dest = (void *)       (dest + dst_offset); 
    src  = (const void *) (src  + src_offset); 

// #bugbug
// Isso pode nos dar problemas.
// ?? Isso ainda é necessário nos dias de hoje ??

    //if ( UseVSync == TRUE){
        //vsync();
    //}

// ================================
// Se for divisível por 8.
// Copy lines
// See:'strength reduction'
// Clipping?
// Não copiamos a parte que está fora da janela do dispositivo.
// memcpy64: 8 bytes per time.

/*
    if ((rectangle_pitch % 8) == 0)
    {
        count = (rectangle_pitch >> 3);
        for (i=0; i < lines; i++)
        {
            if (UseClipping == TRUE)
            {
                if ( (dstFirstLine + i) > deviceHeight )
                { 
                    break; 
                }
                if ( (srcFirstLine + i) > deviceHeight )
                { 
                    break; 
                }
            }
            memcpy64 ( (void *) dest, (const void *) src, count );
            dest += screen_pitch;
            src  += screen_pitch;
        };
        return;
    }
*/

// ================================
// Se for divisível por 8.
// Copy lines using the SSE2 worker.
// Clipping?
// Não copiamos a parte que está fora da janela do dispositivo.

    if ((rectangle_pitch % 8) == 0)
    {
        for (i = 0; i < lines; i++)
        {
            if (UseClipping == TRUE)
            {
                if ((dstFirstLine + i) > deviceHeight)
                {
                    break;
                }
                if ((srcFirstLine + i) > deviceHeight)
                {
                    break;
                }
            }

            // SSE2 optimized copy (nbytes = rectangle_pitch)
            __rect_memcpy_sse2(
                (void *) dest,
                (const void *) src,
                (unsigned long) rectangle_pitch );

            dest += screen_pitch;
            src  += screen_pitch;
        }
        return;
    }

// ================================
// Se for divisível por 4.
// Esse não será usado se for divisóvel por 8.
// Mas será chamado se for menor que 8, apenas 4.
// Copy lines
// See:'strength reduction'
// Clipping?
// Não copiamos a parte que está fora da janela do dispositivo.
// memcpy32: 4 bytes per time.

    if ((rectangle_pitch % 4) == 0)
    {
        count = (rectangle_pitch >> 2);
        for (i=0; i < lines; i++)
        {
            if (UseClipping == TRUE)
            {
                if ((dstFirstLine + i) > deviceHeight)
                { 
                    break; 
                }
                if ((srcFirstLine + i) > deviceHeight)
                { 
                    break; 
                }
            }
            memcpy32 ( (void *) dest, (const void *) src, count );
            //__rect_memcpy32 ( (void *) dest, (const void *) src, count );
            dest += screen_pitch;
            src  += screen_pitch;
        };
        return;
    }

// ================================
// Se não for divisível por 4. (slow)
// Copy lines
// Clipping?
// Não copiamos a parte que está fora da janela do dispositivo.
// memcpy: 1 byte per time.

    if ((rectangle_pitch % 4) != 0)
    {
        for (i=0; i < lines; i++){
            if (UseClipping == TRUE)
            {
                if ((dstFirstLine + i) > deviceHeight)
                { 
                    break; 
                }
                if ((srcFirstLine + i) > deviceHeight)
                { 
                    break; 
                }
            }
            memcpy ( (void *) dest, (const void *) src, rectangle_pitch );
            dest += screen_pitch; 
            src  += screen_pitch; 
        };
        return;
    }
}

//======================================
// Calling kgws in the kernel.
// Using the kgws to refresh the rectangle.
static void 
__kgws_adapter_refresh_rectangle ( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height )
{
    static unsigned long buffer[5];

    buffer[0] = (unsigned long) x;
    buffer[1] = (unsigned long) y;
    buffer[2] = (unsigned long) (width  & 0xFFFF);
    buffer[3] = (unsigned long) (height & 0xFFFF);
    buffer[4] = 0; 

    sc80(10, (unsigned long) buffer, 0, 0);
}

void 
rect_refresh_rectangle_via_kernel(
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height )
{
    __kgws_adapter_refresh_rectangle(x, y, width, height);
}

void 
gws_refresh_rectangle ( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height )
{
    unsigned long dst_surface_base = ____FRONTBUFFER_VA;
    unsigned long src_surface_base = ____BACKBUFFER_VA;

// Given two surfaces, 
// let's copy a rectangle from one surface to another.
// #bugbug
// At this moment we have zero information about
// the surfaces. What are the limits?
// Probably the called function will respect
// the limits of the screen, not a givem DC.

    gws_refresh_rectangle0(
        x, y, width, height, dst_surface_base, src_surface_base );
}

// gws_refresh_rectangle0:
// Copy a rectangle.
// From backbuffer to frontbuffer.
void 
gws_refresh_rectangle0 ( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height,
    unsigned long dst_surface_base,
    unsigned long src_surface_base )
{
// Given two surfaces, 
// let's copy a rectangle from one surface to another.
// #bugbug
// What are the limits of the surfaces.
// Here we're using the context of the device screen.
// When we call the kernel worker it will also respect
// the limits of the screen.

//
// flag
//

// #todo
// Maybe we can include this flag into the
// function's parameters.

    //int fRefreshUsingKGWSAdapter = FALSE;
    int fRefreshUsingKGWSAdapter = TRUE;

// #todo
// Maybe we can include the 'source pointer' into the
// function's parameters.

    void       *dest = (void *)      dst_surface_base;
    const void *src  = (const void*) src_surface_base;

    //loop?
    register unsigned int i=0;
    register int count=0; 
    register unsigned int lines=0;      // quantas linhas.
    unsigned int line_size=0;  // rectangle line size in pixels.

    // screen line size in pixels * bytes per pixel.
    unsigned int pitch=0;  
    // rectangle line size in pixels * bytes per pixel.
    register unsigned int rectangle_pitch=0;  //loop

    unsigned int offset=0;

// 4 = 32bpp
// 3 = 24bpp
    int bytes_count=0;

    //debug_print("gws_refresh_rectangle: :)\n");

    unsigned long X = (unsigned long) (x & 0xFFFF);
    unsigned long Y = (unsigned long) (y & 0xFFFF);
    unsigned long Width  = (unsigned long) (width  & 0xFFFF);
    unsigned long Height = (unsigned long) (height & 0xFFFF);

// ==========================================================
// Refresh in the kernel using the kgws.
// (Output adapter).
    if (fRefreshUsingKGWSAdapter == TRUE)
    {
        //debug_print("gws_refresh_rectangle: Using R0\n");
        __kgws_adapter_refresh_rectangle(X,Y,Width,Height);
        return;
    }

// ==========================================================
// Refresh using the routine inside the ws.

    //debug_print("gws_refresh_rectangle: Using R3\n");

// Device info.
    unsigned long ScreenWidth  = (unsigned long) gws_get_device_width();
    unsigned long ScreenHeight = (unsigned long) gws_get_device_height();
    if (ScreenWidth == 0){
        debug_print("gws_refresh_rectangle: [ERROR] ScreenWidth\n");
        printf     ("gws_refresh_rectangle: [ERROR] ScreenWidth\n");  
        exit(1);
    }
    if (ScreenHeight == 0){
        debug_print("gws_refresh_rectangle: [ERROR] ScreenHeight\n");
        printf     ("gws_refresh_rectangle: [ERROR] ScreenHeight\n");  
        exit(1);
    }
    ScreenWidth  = (ScreenWidth  & 0xFFFF);
    ScreenHeight = (ScreenHeight & 0xFFFF);

// Internal
    line_size = (unsigned int) (width  & 0xFFFF); 
    lines     = (unsigned int) (height & 0xFFFF);

// #test
// Não podemos fazer refresh fora da tela.
// Não por enquanto. 
// precisamos conhecer melhor nossos limites.

    if (Y >= ScreenHeight)
    {
        debug_print("gws_refresh_rectangle: [ERROR]  Y > ScreenHeight\n");
        return;
        //printf     ("gws_refresh_rectangle: [ERROR]  Y > ScreenHeight\n");  
        //exit(1);
    }

    if ( lines > (ScreenHeight-Y) )
    {
        debug_print("gws_refresh_rectangle: [ERROR] lines\n");
        return;
        //printf     ("gws_refresh_rectangle: [ERROR] lines\n");  
        //exit(1);
    }

    switch (SavedBPP){
        case 32:  bytes_count = 4;  break;
        case 24:  bytes_count = 3;  break;
        // ... #todo
        default:
            debug_print ("gws_refresh_rectangle: [ERROR] SavedBPP\n");  
            printf      ("gws_refresh_rectangle: [ERROR] SavedBPP\n");  
            exit(1);
            break;
    };

// pitch - (largura da tela em bytes)
// screen line size in pixels * bytes per pixel.
    pitch = (unsigned int) (bytes_count * ScreenWidth);

// rectangle_pitch - (largura do retângulo em bytes)
// rectangle line size in pixels * bytes per pixel.
    rectangle_pitch = (unsigned int) (bytes_count * line_size);

// #atenção.
    //offset = (unsigned int) BUFFER_PIXEL_OFFSET( x, y );

// 32bpp
    if (bytes_count==4){
        offset = (unsigned int) ( (Y*pitch) + (X<<2) );
    }
// 24bpp
    if (bytes_count==3){
        offset = (unsigned int) ( (Y*pitch) + (bytes_count*X) );
    }

    dest = (void *)       (dest + offset);
    src  = (const void *) (src  + offset);

// #bugbug
// Isso pode nos dar problemas.
// ?? Isso ainda é necessário nos dias de hoje ??
    //vsync ();

    //(line_size * bytes_count) é o número de bytes por linha. 

// #importante
// É bem mais rápido com múltiplos de 4.

// Se for divisível por 4.
// Copia uma linha ou um pouco mais caso não seja divisível por 4.
    if ( (rectangle_pitch % 4) == 0 )
    {
        //debug_print("gws_refresh_rectangle: [1]\n");
    
        count = (rectangle_pitch / 4); 

        for ( i=0; i<lines; i++ ){
            __rect_memcpy32 ( (void *) dest, (const void *) src, count );
            dest += pitch;
            src  += pitch;
        };
        
        /* doom style.
        i=0;
        do{
            __rect_memcpy32 ( (void *) dest, (const void *) src, count );
            dest += pitch;
            src  += pitch;
            i++;
        }while(i<lines);
        */
    }

// Se não for divisível por 4.
    if ( (rectangle_pitch % 4) != 0 )
    {
        //debug_print("gws_refresh_rectangle: [2]\n");
        
        for ( i=0; i < lines; i++ ){
             memcpy ( (void *) dest, (const void *) src, rectangle_pitch );
             dest += pitch;
             src  += pitch;
        };
        
        /* doom style
        i=0;
        do{
            memcpy ( (void *) dest, (const void *) src, rectangle_pitch );
            dest += pitch;
            src  += pitch;
            i++;
        }while(i<lines);
        */
    }
}

void 
backbuffer_draw_rectangle( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height, 
    unsigned int color,
    unsigned long rop_flags )
{
// 1=backbuffer
// 2=frontbuffer
    __drawrectangle0(
        x, y, width, height,
        color,
        rop_flags,
        1 );      // back or front.
}

void 
frontbuffer_draw_rectangle( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height, 
    unsigned int color,
    unsigned long rop_flags )
{
// 1=backbuffer
// 2=frontbuffer
    __drawrectangle0(
        x, y, width, height,
        color,
        rop_flags,
        2 );      // back or front.
}

// __drawrectangle0:
// Draw a rectangle on backbuffer or frontbuffer.
// Service 9.
// #bugbug
// Agora precisamos considerar o limite de apenas 2mb
// de lfb mapeados e de apenas 2 mb de backbuffer mapeados.
// Pois nao queremos escrever em area nao mapeada.
// IN:
// 1=backbuffer
// 2=frontbuffer

static void 
__drawrectangle0( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height, 
    unsigned int color,
    unsigned long rop_flags,
    int back_or_front )
{
    //server_debug_print("__drawrectangle0: :)\n");

// Copy

    unsigned long X      = (x      & 0xFFFF);
    unsigned long Y      = (y      & 0xFFFF);
    unsigned long Width  = (width  & 0xFFFF); 
    unsigned long Height = (height & 0xFFFF);
    unsigned int Color   = color;

// Invalid argument
    if (back_or_front != 1 && back_or_front != 2)
    {
        //panic("__drawrectangle0: back_or_front\n");
        //server_debug_print("__drawrectangle0: back_or_front\n");
        return;
    }

// loop
    unsigned long internal_height = (unsigned long) Height;
// #todo
// Get the clipping window/rectangle.
    struct gws_rect_d  Rect;
    struct gws_rect_d  ClippingRect;
// flag
    int UseClipping = TRUE;
// dc: Clipping
// Clipping support.
    //unsigned long deviceWidth  = (unsigned long) screenGetWidth();
    //unsigned long deviceHeight = (unsigned long) screenGetHeight();
    unsigned long deviceWidth = (unsigned long) gws_get_device_width();
    unsigned long deviceHeight = (unsigned long) gws_get_device_height();

    if ( deviceWidth == 0 || deviceHeight == 0 ){
        //server_debug_print ("__drawrectangle0: [PANIC] w h\n");
        //panic       ("__drawrectangle0: [PANIC] w h\n");
        return;
    }

// Clipping rectangle
// #todo
// It need to be a blobal thing.
// We need to handle the surfaces used by 
// this embedded window server and the loadable one.

    ClippingRect.left   = (unsigned long) 0;
    ClippingRect.top    = (unsigned long) 0;
    ClippingRect.width  = (unsigned long) (deviceWidth  & 0xFFFF);
    ClippingRect.height = (unsigned long) (deviceHeight & 0xFFFF);

    //ClippingRect.right  = (ClippingRect.left + ClippingRect.width);
    //ClippingRect.bottom = (ClippingRect.top + ClippingRect.height);

// #debug
// Provisório

    /*
    if ( ClippingRect.width > 800 ){
        //server_debug_print("__drawrectangle0: width");
        return;
    }
    */
    
    /*
    if ( ClippingRect.height > 600 ){
        //server_debug_print("__drawrectangle0: height");
        return;
    }
    */

    /*
    if ( ClippingRect.right > 800 ){
        //server_debug_print("__drawrectangle0: right");
        return;
    }
    */

    /*
    if ( ClippingRect.bottom > 600 ){
        //server_debug_print("__drawrectangle0: bottom");
        return;
    }
    */
 
//
// == Target rectangle ================
//

    Rect.bg_color = (unsigned int) Color;

// Dimensions
    Rect.left   = (X & 0xFFFF);
    Rect.top    = (Y & 0xFFFF);
    Rect.width  = (Width  & 0xFFFF);
    Rect.height = (Height & 0xFFFF);

//
// Clipping
//

// Limits.

// #todo: 
// Repensar os limites para uma janela.
// Uma janela poderá ser maior que as dimensões de um dispositivo.
// mas não poderá ser maior que as dimensões do backbuffer.
// Ou seja: O dedicated buffer de uma janela deve ser menor que
// o backbuffer.

    //if ( Rect.right  > SavedX ){  Rect.right  = SavedX;  }
    //if ( Rect.bottom > SavedY ){  Rect.bottom = SavedY;  }

    if ( Rect.left   < ClippingRect.left   ){ Rect.left   = ClippingRect.left;   }
    if ( Rect.top    < ClippingRect.top    ){ Rect.top    = ClippingRect.top;    }
    if ( Rect.width  > ClippingRect.width  ){ Rect.width  = ClippingRect.width;  }
    if ( Rect.height > ClippingRect.height ){ Rect.height = ClippingRect.height; }

// Draw
// Draw lines on backbuffer.

    // #bugbug: Provisory
    // if ( internal_height > 600 )
    if ( internal_height > 768 )
    {
        //server_debug_print("__drawrectangle0: internal_height");
        return;
    }


// Paint lines:
// Incrementa a linha a ser pintada.
// See: line.c
// IN:
// 1=backbuffer
// 2=frontbuffer

    unsigned long myright = Rect.left + Rect.width;

    while (1)
    {
        // 1 = backbuffer
        // #ps: Drawing directly into the backbuffer
        if ( back_or_front == 1 ){
            backbuffer_draw_horizontal_line ( 
                Rect.left, Y, myright, Rect.bg_color, rop_flags );
        }

        // 2 = frontbuffer
        // #ps: Drawing directly into the frontbuffer (LFB)
        if ( back_or_front == 2 ){
            frontbuffer_draw_horizontal_line ( 
                Rect.left, Y, myright, Rect.bg_color, rop_flags );
        }

        Y++;

        // #??
        // Porque podemos desejar escrever no backbuffer
        // um retângulo que ultrapasse a área do frontbuffer.
        
        if (UseClipping == TRUE)
        {
            if (Y > (ClippingRect.top + ClippingRect.height))
            {
                break;
            }
        }

        // Decrement the counter for the number of lines
        internal_height--;
        if (internal_height == 0){
            break;
        }
    };


// ??
// Send the rectangle to a list.
// Invalidate
// Sujo de tinta.
    Rect.dirty = TRUE;
}

/*
 * rectBackbufferDrawRectangle0: (API)
 *     Draw a rectangle on backbuffer. 
 */
// #todo
// At this moment, no structure ware invalidated.
// So, the caller needs to specify a rect structure,
// this way we can invalidated it.
// use_kgws?
// TRUE = use kgws.
// FALSE = do not use kgws. #bugbug

void 
rectBackbufferDrawRectangle0 ( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height, 
    unsigned int color,
    int fill,
    unsigned long rop_flags,
    int use_kgws )
{

//
// flag
//

// The rectangle can be painted by the kgws inside the base kernel.
// #todo
// Let's include this flag into the function's parameters.
// #bugbug
// The ws routine is not working everytime we call it.

    // #important: Flag.
    // Draw rectangle using the kernel painter.
    int fDrawRectangleUsingKGWS = (int) use_kgws;
    //int fDrawRectangleUsingKGWS = FALSE;  // #test
    //int fDrawRectangleUsingKGWS = TRUE;   // #test

    struct gws_rect_d rect;

    // debug_print("rectBackbufferDrawRectangle0: :(\n");

// device:
    unsigned long device_w = (unsigned long) gws_get_device_width();
    unsigned long device_h = (unsigned long) gws_get_device_height();
    device_w = (unsigned long) (device_w & 0xFFFF);
    device_h = (unsigned long) (device_h & 0xFFFF);

// #hack provisory
// Resolution limits
  
/*
    if (device_w > 800)
    {
        debug_print("rectBackbufferDrawRectangle0: [FAIL] device_w\n");
        //return; 
    }
*/

/*
    // #hack provisory
    // We dont wanna mess up the memory beyond the buffer
    if (device_h > 600)
    {
        height = 600;
        debug_print("rectBackbufferDrawRectangle0: [FAIL] device_h\n");
        //return; 
    }
*/

// Set values
    rect.left   = (unsigned long) (x      & 0xFFFF);
    rect.top    = (unsigned long) (y      & 0xFFFF);
    rect.width  = (unsigned long) (width  & 0xFFFF);
    rect.height = (unsigned long) (height & 0xFFFF);
// Margins
    //rect.right  = (unsigned long) (rect.left + rect.width);
    //rect.bottom = (unsigned long) (rect.top  + rect.height); 
    rect.bg_color = (unsigned int)(color & 0xFFFFFF);

//
// Checks
//

// #bugbug
// O início não pode ser depois do fim.

    unsigned long __right  = (unsigned long) (rect.left + rect.width);
    unsigned long __bottom = (unsigned long) (rect.top  + rect.height); 


    if (rect.left > __right)
    {
        debug_print("rectBackbufferDrawRectangle0: [FAIL] left > __right\n");
        //#debug
        printf ("rectBackbufferDrawRectangle0: l:%d r:%d\n",
            rect.left, __right );
        exit(0);
        return; 
    }
    if ( rect.top > __bottom )
    { 
        debug_print("rectBackbufferDrawRectangle0: [FAIL] top  > __bottom\n");
        //#debug
        printf ("rectBackbufferDrawRectangle0: t:%d b:%d\n",
            rect.top, __bottom);
        exit(0);
        return; 
    }

// Clip

// Se a largura for maior que largura do dispositivo.
    if (rect.width > device_w){
        rect.width = (unsigned long) device_w;
        //debug_print("rectBackbufferDrawRectangle0: [FAIL] rect.width > device_w\n");
        //return;
    }
// Se a altura for maior que altura do dispositivo.
    if (rect.height > device_h){
        rect.height = (unsigned long) device_h;
        //debug_print("rectBackbufferDrawRectangle0: [FAIL] rect.height > device_h\n");
        //return;
    }

// Limits
// Se for maior que o espaço que sobra, 
// então será igual ao espaço que sobra.

// Empty
    if (fill == TRUE){
        rect.is_filled = FALSE;
    } else if (fill == FALSE){
        rect.is_filled = TRUE;
    };

/*
// #todo
// Desenhar as bordas com linhas
// ou com retangulos

    if (fill==0)
    {
            //  ____
            // |
            //
            
            //board1, borda de cima e esquerda.
            rectBackbufferDrawRectangle ( 
                window->left, window->top,
                window->width, 1, 
                color, 1 );
            rectBackbufferDrawRectangle ( 
                window->left, window->top, 
                1, window->height,
                color, 1 );

            //  
            //  ____|
            //

            //board2, borda direita e baixo.
            rectBackbufferDrawRectangle ( 
                 ((window->left) + (window->width) -1), window->top, 
                 1, window->height, 
                 color, 1 );
            rectBackbufferDrawRectangle ( 
                 window->left, ( (window->top) + (window->height) -1 ),  
                 window->width, 1, 
                 color, 1 );
          
        return;
    }
*/

// Draw:
// Drawing in the kernel using kgws.
// Draw lines on backbuffer.
// Invalidate the rectangle.

    if (fDrawRectangleUsingKGWS == TRUE)
    {
        // debug_print("rectBackbufferDrawRectangle0: Using R0");
        // IN: l,t,w,h,bg color, rop flags.

        __draw_rectangle_via_kgws (
            rect.left, rect.top, rect.width, rect.height,
            rect.bg_color, rop_flags );

        rect.dirty = TRUE;
        return;
    }

//===============================================================
// Draw:
// Draw the rectangle 
// using the routine here in the display server.

/*
// Clip
    if ( rect.width > device_w )
        rect.width = (unsigned long) device_w;
    if ( rect.height > device_h )
        rect.height = (unsigned long) device_h;
*/

/*
// Fail
    if ( rect.left > rect.width  ){ 
        debug_print("rectBackbufferDrawRectangle0: [FAIL] rect.left > rect.width\n");
        return; 
    }
    if ( rect.top  > rect.height ){ 
        debug_print("rectBackbufferDrawRectangle0: [FAIL] rect.top  > rect.height\n");
        return; 
    }
*/

    //#debug
    //printf ("w=%d h=%d l=%d t=%d \n",
        //rect.width, rect.height, rect.left, rect.top );
    //exit(1);
    //asm ("int $3");

// ===============================
// Draw lines on backbuffer.
// It's using the ws routine.
    register unsigned long number_of_lines=0;
    number_of_lines = (unsigned long) rect.height;

// #todo
// Test this one for painting using the ring 3 ws.
// backbuffer_draw_horizontal_line(...)
    while (number_of_lines--)
    {
        // last line?
        if (rect.top >= __bottom)
        {
            break;
        }
        // End of the device screen?
        if (rect.top >= device_h){
            break;
        }

        // Draw horizontal line
        // see: line.c
        // #ps: Drawing directly into the backbuffer
        grBackbufferDrawHorizontalLine ( 
            rect.left, rect.top, __right, 
            (unsigned int) rect.bg_color 
        );

        rect.top++;  // Next line
    };

    rect.dirty = TRUE;  // Invalidate

done:
    return;
}

void 
rectBackbufferDrawRectangle ( 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height, 
    unsigned int color,
    int fill,
    unsigned long rop_flags )
{

// TRUE:
//  + Use the kernel to draw the rectangles.
// FALSE:
//  + Do NOT use the kernel to draw the rectangles.
//  #bugbug: 
//  (The routine here in ring3 is not stable)
// see: config.h

    int UseKernelPainter = TRUE;
    if (USE_KERNEL_TO_DRAW_RECTANGLES == 1){
        UseKernelPainter = TRUE;
    }else if (USE_KERNEL_TO_DRAW_RECTANGLES != 1){
        UseKernelPainter = FALSE;
    }

// Draw the rectangle, using the kernel or not.
    rectBackbufferDrawRectangle0 (
        x, y, width, height,
        color,
        fill,
        rop_flags,
        UseKernelPainter 
    );
}

// Worker
// Called by serviceDrawRectangle() in main.c
// Draw a rectangle inside a window's client area.
// It doesn't create a rectangle object. Just draw it. (No structure)
void
rectBackbufferDrawRectangleInsideWindow (
    int wid, 
    unsigned long x, 
    unsigned long y, 
    unsigned long width, 
    unsigned long height, 
    unsigned int color,
    int fill,
    unsigned long rop )
{
    struct gws_window_d *window;
    unsigned long rel_left = x;
    unsigned long rel_top  = y;

// Window
    wid = (int) (wid & 0xFFFFFFFF);
    if (wid < 0 || wid >= WINDOW_COUNT_MAX)
        return;
    window = (struct gws_window_d *) windowList[wid];
    if ((void*)window == NULL)
        return;
    if (window->magic != 1234)
        return;
    // Only overlapped windows have a client area
    if (window->type != WT_OVERLAPPED) {
        return;
    }

// Clipping
// Calculating the absolute values for the rectangle
// given the absolute values for the window and 
// the relative values for the client area.

    // Absolute left
    unsigned long abs_left = 
        (window->absolute_x + window->rcClient.left + rel_left);

    // Absolute top
    unsigned long abs_top  = 
        (window->absolute_y + window->rcClient.top + rel_top);

// Real clipping

    // Horizontal
    unsigned long available_w = 
        (window->absolute_x + window->rcClient.left + window->rcClient.width) - abs_left;
    if (width > available_w)
        width = available_w;

    // Vertical
    unsigned long available_h = 
        (window->absolute_y + window->rcClient.top + window->rcClient.height) - abs_top;
    if (height > available_h)
        height = available_h;

/*
    printf("abs_left=%d abs_top=%d w=%d b=%d\n",
        abs_left, 
        abs_top,
        width, 
        height );
    while(1){}
*/

// Draw
// See: rect.c
    rectBackbufferDrawRectangle ( 
        abs_left, 
        abs_top, 
        width, 
        height, 
        (unsigned int) color,
        (int) fill,
        (unsigned long) rop );

// Optional: refresh immediately 
    //if (Show == TRUE)
        //gws_refresh_rectangle(abs_left, abs_top, width, height);
}

// #todo
// The structure needs to have all the information
// we need to redraw the given rectangle.
// # not tested yet.
int update_rectangle(struct gws_rect_d *rect)
{
    unsigned long Left=0;
    unsigned long Top=0;
    unsigned long Width=0;
    unsigned long Height=0;

    unsigned int Color=0;
    unsigned long rop=0;
    int fill=TRUE;

// Parameters:
    if ((void*) rect == NULL){
        goto fail;
    }
    if (rect->used != TRUE) { goto fail; }
    if (rect->magic != 1234){ goto fail; }

// Values
    Left   = (unsigned long) (rect->left   & 0xFFFF); 
    Top    = (unsigned long) (rect->top    & 0xFFFF); 
    Width  = (unsigned long) (rect->width  & 0xFFFF); 
    Height = (unsigned long) (rect->height & 0xFFFF);

    Color = (unsigned int) (rect->bg_color & 0xFFFFFFFF); 
    rop = (unsigned long) rect->rop;
    fill = TRUE; // rect->is_filled;


// Paint it into the backbuffer. (No return value)
    rectBackbufferDrawRectangle ( 
        (unsigned long) Left, 
        (unsigned long) Top,
        (unsigned long) Width,
        (unsigned long) Height,
        (unsigned int) Color,
        (int) fill,               // fill it or not?
        (unsigned long) rop 
    );

    rect->dirty = TRUE;  // Invalidate rectangle
    return 0;

fail:
    return (int) -1;
}

// Drawing a rectangle inside a given canvas,
// given its device context.
void
dc_draw_rectangle0(
    struct dccanvas_d *dc,
    unsigned long left,
    unsigned long top,
    unsigned long width,
    unsigned long height,
    unsigned int color,
    unsigned long rop )
{
    int i=0;
    int NumberOfLines=0;

    if ((void*) dc == NULL){
        printf("dc_draw_rectangle0: dc\n");
        goto fail;
    }

    unsigned long DeviceWidth = dc->device_width;
    unsigned long DeviceHeight = dc->device_height;
    // ...

//
// Clipping
//

    // Starting out of limits
    if (left >= DeviceWidth){
        printf("dc_draw_rectangle0: left\n");
        return;
    }
    if (top >= DeviceHeight){
        printf("dc_draw_rectangle0: top\n");
        return;
    }

    // Available space
    unsigned long w_space = (DeviceWidth - left);
    unsigned long h_space = (DeviceHeight - top);
    // Final values
    unsigned long final_width = width;
    unsigned long final_height = height;

    if (width > w_space)
        final_width = w_space;
    if (height > h_space)
        final_height = h_space;

    if (final_width == 0){
        printf("dc_draw_rectangle0: final_width\n");
        return;
    }
    if (final_height == 0){
        printf("dc_draw_rectangle0: final_height\n");
        return;
    }

    unsigned long __right  = (unsigned long) (left + final_width);
    //unsigned long __bottom = (unsigned long) (top  + final_height); 

    if (__right > DeviceWidth)
        __right = DeviceWidth;
    //if (__bottom > DeviceHeight)
        //__bottom = DeviceHeight;

    NumberOfLines = final_height;

// Drawing multiple lines inside the canvas

    for (i=0; i<NumberOfLines; i++)
    {
        dc_draw_horizontal_line ( 
            dc,
            left,      // x1
            (top +i),  // y 
            __right,   // x2 
            color,
            rop 
        );
    };

fail:
    return;
}

//
// End
//

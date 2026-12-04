// main.c - doodle.bin application
// Gramado OS client-side GUI app: Doodle (freehand drawing)
// Created by Fred Nora / Vibe, 2026.
//
// Rebuilt on the exact same routines as the Sysinfo / Power / Launch
// examples, which are known to be stable:
//  - gws_refresh_window() right after creating the window;
//  - the wproxy update (sc80 48) with the frame and client-area
//    rectangles. Without it the mouse events do not reach the app
//    correctly;
//  - on_button_pressed / on_button_released / on_button_clicked;
//  - hover tracking on MSG_MOUSEMOVE;
//  - press effect on MSG_MOUSEPRESSED, action on MSG_MOUSERELEASED;
//  - the same event loop: shared-flags blit check, then rtl_get_event()
//    handing the event to the procedure. No display-server pump.
//    The loop only breaks on isTimeToQuit, like Sysinfo.
//  - No printf in the event path.
//
// What it does:
//  - Press and drag the mouse inside the client area to draw.
//  - "Color" cycles the pen through a small palette.
//  - "Clear" wipes the canvas.
//  - "Close" (or Q) quits.
//
// Keyboard:
//   C            cycle the pen color
//   X            clear the canvas
//   Q            quit

#include <types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <rtl/gramado.h>

#include <gws.h>
#include <libgui.h>

// Set to 1 to get messages on the console.
#define DOODLE_DEBUG  0
#if DOODLE_DEBUG
#define DOODLE_LOG(...)  printf(__VA_ARGS__)
#else
#define DOODLE_LOG(...)  ((void)0)
#endif

// Frame colors (drawn just outside the button)
#define FRAME_THICKNESS   2
#define FRAME_HOVER_COLOR  0x000060C0
#define FRAME_NONE_COLOR   COLOR_WHITE   // same as the client background

// The canvas (drawing area) background
#define CANVAS_BG_COLOR    COLOR_WHITE

// Brush
#define BRUSH_SIZE   3     // brush is a BRUSH_SIZE x BRUSH_SIZE square
#define BRUSH_STEP   2     // interpolation step between two events

// Bar layout
#define BAR_H        48    // area reserved for the buttons at the bottom
#define CHAR_WIDTH   8
#define CHAR_HEIGHT  8

static int isTimeToQuit = FALSE;

// Globals
struct gws_display_d *Display;
struct dccanvas_d *dc00;

static int client_fd   = -1;
static int main_window = -1;

static unsigned long __sh_flags = 0;

// ----------------------------------------------------
// The buttons
// ----------------------------------------------------
struct button_info_d
{
    int button_id;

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

// button_id = index + 1
#define BTN_COLOR  1
#define BTN_CLEAR  2
#define BTN_CLOSE  3

struct doodle_item_d
{
    struct button_info_d info;
    struct ui_component_d *uic;
    const char *label;
    char key;              // shortcut (lowercase)
};

static struct doodle_item_d  ItemList[] = {
    { {0}, NULL, "Color", 'c' },
    { {0}, NULL, "Clear", 'x' },
    { {0}, NULL, "Close", 'q' }
};
#define ITEM_COUNT  (int)(sizeof(ItemList)/sizeof(ItemList[0]))

// ----------------------------------------------------
// State
// ----------------------------------------------------
static int __hover_button_id  = -1;   // Invalidate.
static int __mouse_pressed_id = -1;   // Pressed with the mouse
static int __key_pressed_id   = -1;   // Pressed with the keyboard

// Position of the pointer at the time of the event.
// Filled by the input loop from the event buffer.
static unsigned long last_x = 0;
static unsigned long last_y = 0;

// Drawing state
static int    drawing = FALSE;        // The pen is down.
static int    has_last = FALSE;       // There is a last pen position.
static long   pen_x = 0;
static long   pen_y = 0;

// Palette
#define PALETTE_COUNT  6
static const unsigned int Palette[PALETTE_COUNT] = {
    0x00000000,   // black
    0x00B00000,   // red
    0x00008040,   // green
    0x000000B0,   // blue
    0x00C06000,   // orange
    0x007000A0    // purple
};
static int palette_index = 0;

// The canvas rectangle (relative to the client area).
// The buttons live below it, inside the bottom bar.
static unsigned long canvas_w = 0;
static unsigned long canvas_h = 0;

// -----------------
static void on_button_pressed(int button_id);
static void on_button_released(int button_id);
static void on_button_clicked(int button_id);

static int  __hit_test_button(unsigned long rel_mx, unsigned long rel_my);
static void layout_items(struct gws_window_info_d *wi);
static void update_children(int fd);

// =====================================================
// Drawing helpers
// =====================================================

// Fill a rectangle, clipped against the dc. ROP_COPY only.
static void
doodle_fill_rect(
    long x, long y, long w, long h,
    unsigned int color )
{
    long x2, y2, yy, xx;
    long dw, dh;
    unsigned char *row;
    unsigned int c = (color & 0x00FFFFFF);
    unsigned char b = (unsigned char)( c        & 0xFF);
    unsigned char g = (unsigned char)((c >> 8)  & 0xFF);
    unsigned char r = (unsigned char)((c >> 16) & 0xFF);

    if ((void*) dc00 == NULL || (void*) dc00->data == NULL)
        return;
    if (w <= 0 || h <= 0)
        return;

    dw = (long) dc00->device_width;
    dh = (long) dc00->device_height;

    x2 = x + w;
    y2 = y + h;
    if (x  < 0)  x  = 0;
    if (y  < 0)  y  = 0;
    if (x2 > dw) x2 = dw;
    if (y2 > dh) y2 = dh;
    if (x >= x2 || y >= y2)
        return;

    for (yy = y; yy < y2; yy++)
    {
        row = (unsigned char *) dc00->data + ((unsigned long) yy * dc00->pitch);

        if (dc00->bpp == 32)
        {
            unsigned int *p = (unsigned int *) (row + ((unsigned long) x << 2));
            for (xx = x; xx < x2; xx++)
                *p++ = c;
        }
        else if (dc00->bpp == 24)
        {
            unsigned char *p = row + ((unsigned long) x * 3);
            for (xx = x; xx < x2; xx++)
            {
                p[0] = b;
                p[1] = g;
                p[2] = r;
                p += 3;
            }
        }
    }
}

// One dab of the brush: a small filled square around (x,y),
// clipped against the canvas rectangle.
static void
doodle_brush_dab(long x, long y, unsigned int color)
{
    long half = (BRUSH_SIZE / 2);
    long cx = x - half;
    long cy = y - half;
    long w = BRUSH_SIZE;
    long h = BRUSH_SIZE;
    long x2 = cx + w;
    long y2 = cy + h;

    // Clip against the canvas rectangle.
    if (cx < 0) { w += cx; cx = 0; }
    if (cy < 0) { h += cy; cy = 0; }
    if (x2 > (long) canvas_w) w = (long) canvas_w - cx;
    if (y2 > (long) canvas_h) h = (long) canvas_h - cy;
    if (w <= 0 || h <= 0)
        return;

    doodle_fill_rect(cx, cy, w, h, color);
}

// Draw a line of dabs from the last pen position to (x,y).
// Bresenham-less: we walk in small steps along the segment.
static void
doodle_stroke_to(long x, long y, unsigned int color)
{
    long dx = x - pen_x;
    long dy = y - pen_y;
    long steps;
    long i;
    long sx, sy;

    if (has_last != TRUE)
    {
        pen_x = x;
        pen_y = y;
        has_last = TRUE;
        doodle_brush_dab(x, y, color);
        return;
    }

    steps = (dx < 0) ? -dx : dx;
    if (steps < ((dy < 0) ? -dy : dy))
        steps = (dy < 0) ? -dy : dy;
    if (steps > 1000)
        steps = 1000;   // safety for jumps

    for (i = 1; i <= steps; i += BRUSH_STEP)
    {
        sx = pen_x + ((dx * i) / steps);
        sy = pen_y + ((dy * i) / steps);
        doodle_brush_dab(sx, sy, color);
    };

    pen_x = x;
    pen_y = y;
}

// The current pen color.
static unsigned int pen_color(void)
{
    if (palette_index < 0 || palette_index >= PALETTE_COUNT)
        return 0x00000000;
    return Palette[palette_index];
}

// Show which color is active, at the left of the bottom bar.
static void draw_palette_indicator(void)
{
    unsigned long sw = 20;
    unsigned long sh = 20;
    long y;

    if ((void*) dc00 == NULL)
        return;

    y = (long) canvas_h + 4;
    if (y < 0)
        return;

    // The swatch, with a dark border.
    doodle_fill_rect(8, y, sw, sh, 0x00000000);
    doodle_fill_rect(9, y + 1, sw - 2, sh - 2, pen_color());
}

// libgui_drawstring_dc() does not clip, so we cut the string here.
// Same helper as in the Sysinfo example.
static void
draw_text_clipped(
    unsigned long x,
    unsigned long y,
    unsigned long max_x,
    unsigned long max_y,
    const char *text )
{
    char buf[160];
    unsigned long max_chars;

    if ((void*) dc00 == NULL || (void*) text == NULL)
        return;
    if (x >= max_x)
        return;
    if (y + CHAR_HEIGHT > max_y)
        return;

    max_chars = (max_x - x) / CHAR_WIDTH;
    if (max_chars > (sizeof(buf) - 1))
        max_chars = (sizeof(buf) - 1);
    if (max_chars == 0)
        return;

    strncpy(buf, text, max_chars);
    buf[max_chars] = '\0';

    libgui_drawstring_dc(dc00, x, y, COLOR_BLACK, COLOR_WHITE, 0, buf);
}

// =====================================================
// Frames: hover (blue)
// =====================================================

// Redraw the frame around one button, given its id.
static void draw_item_frame(int button_id)
{
    struct doodle_item_d *it;
    unsigned int color = FRAME_NONE_COLOR;
    long x, y, w, h, t = FRAME_THICKNESS;

    if (button_id < 1 || button_id > ITEM_COUNT)
        return;
    if ((void*) dc00 == NULL)
        return;

    it = &ItemList[button_id - 1];

    if (button_id == __hover_button_id)
        color = FRAME_HOVER_COLOR;

    x = (long) it->info.left   - t;
    y = (long) it->info.top    - t;
    w = (long) it->info.width  + (t * 2);
    h = (long) it->info.height + (t * 2);

    doodle_fill_rect(x,         y,         w, t,         color);  // top
    doodle_fill_rect(x,         y + h - t, w, t,         color);  // bottom
    doodle_fill_rect(x,         y + t,     t, h - (t*2), color);  // left
    doodle_fill_rect(x + w - t, y + t,     t, h - (t*2), color);  // right
}

static void set_hover(int button_id)
{
    int old = __hover_button_id;

    if (button_id == old)
        return;

    __hover_button_id = button_id;
    draw_item_frame(old);
    draw_item_frame(button_id);
}

// =====================================================
// Button handlers (same roles as in the Power example)
// =====================================================

// For visual effects
static void on_button_pressed(int button_id)
{
    if (button_id < 1 || button_id > ITEM_COUNT)
        return;

    libgui_on_button_pressed(ItemList[button_id - 1].uic, dc00);
}

// For visual effects
static void on_button_released(int button_id)
{
    if (button_id < 1 || button_id > ITEM_COUNT)
        return;

    libgui_on_button_released(ItemList[button_id - 1].uic, dc00);
}

// Handle click events for components
static void on_button_clicked(int button_id)
{
    switch (button_id)
    {
        case BTN_COLOR:
            DOODLE_LOG("doodle: Color\n");
            palette_index++;
            if (palette_index >= PALETTE_COUNT)
                palette_index = 0;
            draw_palette_indicator();
            break;

        case BTN_CLEAR:
            DOODLE_LOG("doodle: Clear\n");
            update_children(client_fd);   // Full repaint
            break;

        case BTN_CLOSE:
            DOODLE_LOG("doodle: Close\n");
            isTimeToQuit = TRUE;
            break;

        default:
            break;
    };
}

// Hit-test for the buttons
static int __hit_test_button(unsigned long rel_mx, unsigned long rel_my)
{
    int i;
    struct button_info_d *b;

    for (i = 0; i < ITEM_COUNT; i++)
    {
        b = &ItemList[i].info;

        if ( rel_mx >= b->left &&
             rel_mx <  b->left + b->width &&
             rel_my >= b->top  &&
             rel_my <  b->top  + b->height )
        {
            return (int) b->button_id;
        }
    }

    return -1;
}

// Which button does this key activate? (-1 = none)
static int __key_to_button_id(unsigned long key)
{
    int i;
    char c = (char) key;

    if (c >= 'A' && c <= 'Z')
        c = (char)(c + 32);

    for (i = 0; i < ITEM_COUNT; i++)
    {
        if (ItemList[i].key == c)
            return ItemList[i].info.button_id;
    }

    return -1;
}

// =====================================================
// Layout and painting
// =====================================================

// Compute the position and dimension of every button.
// The buttons are evenly spaced inside the bottom bar.
// The canvas rectangle is everything above it.
static void layout_items(struct gws_window_info_d *wi)
{
    int i;
    unsigned long button_w = wi->cr_width / (ITEM_COUNT + 2);
    unsigned long button_h = BAR_H - 16;
    unsigned long bar_y;
    unsigned long center_x;

    if (button_h < 28)
        button_h = 28;

    if (wi->cr_height > BAR_H)
        bar_y = wi->cr_height - BAR_H;
    else
        bar_y = 0;

    // The canvas rectangle is the area above the bar.
    canvas_w = wi->cr_width;
    canvas_h = bar_y;
    if (canvas_h > FRAME_THICKNESS)
        canvas_h -= FRAME_THICKNESS;

    for (i = 0; i < ITEM_COUNT; i++)
    {
        // Centers spread across the width, after the palette indicator.
        center_x = 40 + (((2 * i) + 1) * (wi->cr_width - 40)) / (2 * ITEM_COUNT);

        ItemList[i].info.button_id = i + 1;

        // Relative values
        ItemList[i].info.left   = center_x - (button_w / 2);
        ItemList[i].info.top    = bar_y + (BAR_H - button_h) / 2;
        ItemList[i].info.width  = button_w;
        ItemList[i].info.height = button_h;

        // Absolute values
        ItemList[i].info.absolute_left =
            wi->left + wi->cr_left + ItemList[i].info.left;
        ItemList[i].info.absolute_top =
            wi->top + wi->cr_top + ItemList[i].info.top;
    }
}

// ----------------------------------------------------
// Worker: update children on paint
// ----------------------------------------------------
static void update_children(int fd)
{
    struct gws_window_info_d  wi;
    int i;

    // Only server call here
    gws_get_window_info(fd, main_window, &wi);

    if ((void*)dc00 == NULL)
        return;

    layout_items(&wi);

    // Local DC drawing only:
    // The whole client area. The bar is the same color,
    // the canvas rectangle is where the strokes live.
    doodle_fill_rect(0, 0, wi.cr_width, wi.cr_height, COLOR_WHITE);

    // A separator line between the canvas and the bar.
    doodle_fill_rect(
        0, canvas_h, wi.cr_width, 1, 0x00000000 );

    // Buttons: redraw locally.
    // The component keeps its status, so a pressed button stays pressed.
    for (i = 0; i < ITEM_COUNT; i++)
    {
        libgui_set_ui_component_position(
            ItemList[i].uic,
            ItemList[i].info.left,
            ItemList[i].info.top );
        libgui_set_ui_component_dimension(
            ItemList[i].uic,
            ItemList[i].info.width,
            ItemList[i].info.height );
        libgui_set_ui_component_flags(ItemList[i].uic, (0x0001 | 0x0002));
        libgui_redraw_ui_component(ItemList[i].uic, dc00);
    }

    // The palette indicator and the frames go on top.
    draw_palette_indicator();
    for (i = 0; i < ITEM_COUNT; i++)
        draw_item_frame(ItemList[i].info.button_id);

    // The strokes are gone after a full repaint.
    has_last = FALSE;
}

// ----------------------------------------------------
// Procedure: handles events
// ----------------------------------------------------
static int
doodleProcedure(
    int fd,
    int event_window,
    int event_type,
    unsigned long long1,
    unsigned long long2 )
{
    int ButtonId = -1;

    if (fd < 0 || event_window < 0 || event_type < 0)
        return 0;

    switch (event_type)
    {
    // Null event
    case 0:
        return 0;
        break;

    // Only draws what we have.
    case MSG_PAINT:
        update_children(fd);
        return 0;
        break;

    // Keyboard: the press effect on key down,
    // the action on key up. Just like the Power example.
    case MSG_KEYDOWN:
        ButtonId = __key_to_button_id(long1);
        // Ignore the auto-repeat: only the first key down counts.
        if (ButtonId > 0 && __key_pressed_id != ButtonId)
        {
            __key_pressed_id = ButtonId;
            on_button_pressed(ButtonId);  // Visual effect
        }
        return 0;
        break;

    case MSG_KEYUP:
        ButtonId = __key_to_button_id(long1);
        if (ButtonId > 0 && __key_pressed_id == ButtonId)
        {
            __key_pressed_id = -1;
            on_button_released(ButtonId);  // Visual effect
            on_button_clicked(ButtonId);   // Action
        }
        return 0;
        break;

    case MSG_SYSKEYDOWN:
        return 0;
        break;

    case MSG_MOUSEMOVE:
        // long1/long2: pointer position, relative to the client area.

        // Drawing? Paint the stroke.
        if (drawing == TRUE)
        {
            long mx = (long) long1;
            long my = (long) long2;

            // Only inside the canvas rectangle.
            if (mx >= 0 && my >= 0 &&
                mx < (long) canvas_w && my < (long) canvas_h)
            {
                doodle_stroke_to(mx, my, pen_color());
            }
            else
            {
                // Outside the canvas: lift the pen.
                has_last = FALSE;
            }
        };

        ButtonId = (int) __hit_test_button(long1, long2);
        set_hover(ButtonId);   // Frame effect
        return 0;
        break;

    case MSG_MOUSEPRESSED:
        // The pointer position is in last_x/last_y
        // (saved by the input loop from RTLEventBuffer[4]/[5]).
        ButtonId = (int) __hit_test_button(last_x, last_y);
        if (ButtonId < 0)
            ButtonId = __hover_button_id;

        __mouse_pressed_id = ButtonId;

        // Pressing the canvas starts a stroke.
        if (ButtonId < 0 &&
            (long) last_x < (long) canvas_w &&
            (long) last_y < (long) canvas_h)
        {
            drawing = TRUE;
            has_last = FALSE;
            doodle_brush_dab((long) last_x, (long) last_y, pen_color());
        }
        else if (ButtonId > 0)
        {
            on_button_pressed(ButtonId);  // Visual effect
        }
        return 0;
        break;

    case MSG_MOUSERELEASED:
        // The pen goes up.
        if (drawing == TRUE)
        {
            drawing = FALSE;
            has_last = FALSE;
        };

        if (__mouse_pressed_id > 0)
        {
            on_button_released(__mouse_pressed_id);  // Visual effect

            // A click only counts if the pointer is still
            // over the button that was pressed.
            ButtonId = (int) __hit_test_button(last_x, last_y);
            if (ButtonId < 0)
                ButtonId = __hover_button_id;

            if (ButtonId == __mouse_pressed_id)
                on_button_clicked(ButtonId);  // Action

            __mouse_pressed_id = -1;
        }
        return 0;
        break;

    case MSG_CLOSE:
        isTimeToQuit = TRUE;
        return 0;
        break;
    }

    return 0;
}

// ----------------------------------------------------
// Main
// ----------------------------------------------------

int main(int argc, char *argv[])
{
    int i;

    isTimeToQuit = FALSE;

    // Connect to display server
    Display = gws_open_display("display:name.0");
    if (!Display)
        return EXIT_FAILURE;

    client_fd = Display->fd;
    if (client_fd <= 0)
        return EXIT_FAILURE;

    // Screen size
    unsigned long screen_w = gws_get_system_metrics(1);
    unsigned long screen_h = gws_get_system_metrics(2);

    // Initialize libgui
    if (libgui_initialize() < 0) {
        printf("doodle: libgui_initialize fail\n");
        exit(1);
    }

    // Window geometry
    unsigned long win_w = (screen_w * 6) / 10;
    unsigned long win_h = (screen_h * 6) / 10;
    unsigned long win_x = (screen_w - win_w) / 2;
    unsigned long win_y = (screen_h - win_h) / 2;

    // Create main window
    main_window = gws_create_window(client_fd, WT_OVERLAPPED,
        WINDOW_STATUS_ACTIVE, WINDOW_STATE_NORMAL,
        "Doodle",
        win_x, win_y, win_w, win_h,
        0, WS_APP, COLOR_WINDOW, COLOR_WINDOW);

    if (main_window < 0) {
        printf("doodle: main_window fail\n");
        exit(0);
    }
    gws_refresh_window(client_fd, main_window);

    // Get information about the window
    struct gws_window_info_d wi;
    gws_get_window_info(client_fd, main_window, &wi);

// ============================================================
// Update the wproxy structure that belongs to this thread.
// (Same as the Sysinfo example. Without it the mouse events
// do not reach the app correctly.)

    unsigned long m[10];
    int mytid = gettid();
    m[0] = (unsigned long) (mytid & 0xFFFFFFFF);

    // Frame/chrome rectangle
    m[1] = wi.left;
    m[2] = wi.top;
    m[3] = wi.width;
    m[4] = wi.height;

    // Client area rectangle
    m[5] = wi.cr_left;
    m[6] = wi.cr_top;
    m[7] = wi.cr_width;
    m[8] = wi.cr_height;

    sc80( 48, &m[0], &m[0], &m[0] );

// ============================================================
// Getting the flag earlier. This way we can use it in the loop.

    __sh_flags = (unsigned long) wi.sh_flags;

// ============================================================
// Create DC for client area

    dc00 = libgui_create_dc(
        wi.ca_canvas_base_address,
        wi.ca_canvas_width,
        wi.ca_canvas_height,
        wi.ca_canvas_bpp );
    if (!dc00) {
        printf("doodle: dc00 fail\n");
        exit(1);
    }

// ============================================================
// Create the buttons.
// The layout gives the position and dimension of each one.

    layout_items(&wi);

    for (i = 0; i < ITEM_COUNT; i++)
    {
        ItemList[i].uic = libgui_create_ui_component(
            dc00,
            UI_COMPONENT_BUTTON,  // type 1 = button
            ItemList[i].info.left,
            ItemList[i].info.top,
            ItemList[i].info.width,
            ItemList[i].info.height,
            ItemList[i].label,
            (0x0001|0x0002) );
        if ((void*) ItemList[i].uic == NULL){
            printf("doodle: on button %d\n", i);
            exit(1);
        }
    }

    // Activate main window
    gws_set_active(client_fd, main_window);

    // First paint
    update_children(client_fd);

//
// Event loop
//

// #ps:
// The purpose of this loop is only get system events,
// not to get events from the display server.
// We do this for performance reasons.
// The loop only breaks on isTimeToQuit, like Sysinfo.

    while (1) {

        if (isTimeToQuit == TRUE)
            break;

        // Shared flags handling (same as Power app)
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
        }

        // Pump events from Input Broker (system events)
        if (rtl_get_event() == TRUE)
        {
            last_x = (unsigned long) RTLEventBuffer[4];
            last_y = (unsigned long) RTLEventBuffer[5];

            // IN: wid, event type, VK, scancode.
            doodleProcedure(
                client_fd,
                (int) RTLEventBuffer[0],
                (int) RTLEventBuffer[1],
                (unsigned long) RTLEventBuffer[2],
                (unsigned long) RTLEventBuffer[3] );
            RTLEventBuffer[1] = 0; // clear after dispatch
        }
    };

    if (isTimeToQuit == TRUE){
        printf("doodle: Close window\n");
        gws_destroy_window(client_fd, main_window);
    }

    if (client_fd > 0)
        close(client_fd);

    return EXIT_SUCCESS;
}

// =====================================================
// Makefile (place as ../doodle/Makefile, next to main.c;
// it mirrors the sysinfo/Makefile of this same folder)
// =====================================================
//
// # Doodle App
//
// VERSION = 0
// PATCHLEVEL = 0
// SUBLEVEL = 0
// EXTRAVERSION =
//
// linkFlags  = -m elf_x86_64 \
// -s -x -static -T ../link.ld
//
// # usermode cross compiler flags.
// CFLAGS = -Wall
// CFLAGS += -Wundef
// CFLAGS += -Wmissing-prototypes
// CFLAGS += -Wno-uninitialized
// CFLAGS += -Wno-format-security
// CFLAGS += -Wno-trigraphs
// CFLAGS += -Werror=strict-prototypes
// CFLAGS += -Werror=implicit-function-declaration
// CFLAGS += -Werror=return-type
// CFLAGS += -std=gnu89
// CFLAGS += -m64
// CFLAGS += -s
// CFLAGS += -static
// CFLAGS += -fcommon
// CFLAGS += -fgnu89-inline
// CFLAGS += -finline-functions
// CFLAGS += -fshort-wchar
// CFLAGS += -ffreestanding
// CFLAGS += -fleading-underscore
// CFLAGS += -fstrict-overflow
// CFLAGS += -nostdlib
// CFLAGS += -nodefaultlibs
// CFLAGS += -nostdinc
// CFLAGS += -fno-builtin
// CFLAGS += -fno-stack-protector
// CFLAGS += -fno-strict-aliasing
// CFLAGS += -fno-PIE
// CFLAGS += -fno-pie
// CFLAGS += -fno-omit-frame-pointer
// CFLAGS += -fno-optimize-sibling-calls
//
// # rtl
// LIBC      = ../../api/garden/rtl/include/
// LIBCOBJ   = ../../api/garden/rtl/obj
//
// # libgws - (Using the server-side services)
// LIBGWS    = ../../api/gthouse/libgws/include/
// LIBGWSOBJ = ../../api/gthouse/libgws/obj
//
// # libgui - Client-side services
// LIBGUI    = ../../api/gthouse/libgui/include/
// LIBGUIOBJ = ../../api/gthouse/libgui/obj
//
// # Objects
// myObjects = crt0.o rtl.o \
// ctype.o stdio.o fcntl.o stdlib.o string.o unistd.o termios.o ioctl.o \
// socket.o inet.o \
// math.o \
// libgws.o libgui.o \
// main.o
//
// .PHONY: all all-c hello-link finalize clean
//
// all: main.o all-c hello-link finalize clean
// 	@echo "Ok?"
// main.o:
// 	gcc -c main.c $(CFLAGS) -I $(LIBC) -I $(LIBGWS) -I $(LIBGUI) -o main.o
//
// all-c:
// 	cp $(LIBCOBJ)/crt0.o  .
// 	cp $(LIBCOBJ)/rtl.o  .
// 	cp $(LIBCOBJ)/ctype.o   .
// 	cp $(LIBCOBJ)/stdio.o .
// 	cp $(LIBCOBJ)/fcntl.o .
// 	cp $(LIBCOBJ)/stdlib.o .
// 	cp $(LIBCOBJ)/string.o .
// 	cp $(LIBCOBJ)/unistd.o  .
// 	cp $(LIBCOBJ)/termios.o  .
// 	cp $(LIBCOBJ)/ioctl.o  .
// 	cp $(LIBCOBJ)/socket.o  .
// 	cp $(LIBCOBJ)/math.o  .
// 	cp $(LIBCOBJ)/inet.o  .
// 	cp $(LIBGWSOBJ)/libgws.o .
// 	cp $(LIBGUIOBJ)/libgui.o .
//
// hello-link:
// 	ld $(linkFlags) -o DOODLE.BIN $(myObjects)
// finalize:
// 	cp DOODLE.BIN  ../bin
// clean:
// 	-rm *.o
// 	-rm DOODLE.BIN
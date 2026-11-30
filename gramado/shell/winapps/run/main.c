// main.c
// Gramado OS - RUN.BIN
// Type a program name in the editbox and launch it.
//
// Features:
//  - Large focused editbox
//  - Typing + Backspace + Esc (clear)
//  - Enter or "Run" button launches the command
//  - Visual press/release on the Run button
//  - Hover + keyboard focus frames
//  - Footer feedback
//  - Same event loop style as Launch / Power

#include <types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <rtl/gramado.h>

#include <gws.h>
#include <libgui.h>

// #include "run.h"   // optional, can be empty for now

// ----------------------------------------------------
// Debug
// ----------------------------------------------------
#define RUN_DEBUG  0
#if RUN_DEBUG
#define RUN_LOG(...)  printf(__VA_ARGS__)
#else
#define RUN_LOG(...)  ((void)0)
#endif

// ----------------------------------------------------
// Colors / frames
// ----------------------------------------------------
#define FRAME_THICKNESS    2
#define FRAME_HOVER_COLOR  0x000060C0
#define FRAME_FOCUS_COLOR  0x00000000
#define FRAME_NONE_COLOR   COLOR_WHITE

// ----------------------------------------------------
// Globals
// ----------------------------------------------------
struct gws_display_d *Display;
struct dccanvas_d    *dc00 = NULL;

static int main_window = -1;
static int isTimeToQuit = FALSE;

static unsigned long __sh_flags = 0;

// Components
struct ui_component_d *uic_editbox = NULL;
struct ui_component_d *uic_btn_run = NULL;
struct ui_component_d *uic_btn_clear = NULL;
struct ui_component_d *uic_footer = NULL;
struct ui_component_d *uic_title = NULL;

// Simple button tracking (only two real buttons)
struct button_info_d
{
    int button_id;
    unsigned long left, top, width, height;
    unsigned long absolute_left, absolute_top;
};

static struct button_info_d BtnRun;
static struct button_info_d BtnClear;

#define BTN_RUN    1
#define BTN_CLEAR  2

// State
static int __hover_button_id   = -1;
static int __mouse_pressed_id  = -1;
static int __key_pressed_id    = -1;
static int __focus_button_id   = BTN_RUN;   // default focus on Run

static unsigned long last_x = 0;
static unsigned long last_y = 0;

// ----------------------------------------------------
// Text helpers (will later move into libgui)
// ----------------------------------------------------
#define EDITBOX_MAX  240

static void editbox_set_text(struct ui_component_d *uic, const char *text)
{
    size_t n;
    if (!uic || !text) return;

    n = strlen(text);
    if (n >= sizeof(uic->label))
        n = sizeof(uic->label) - 1;

    memcpy(uic->label, text, n);
    uic->label[n] = '\0';
    uic->label_size = (int) n;
}

static void editbox_append_char(struct ui_component_d *uic, char c)
{
    if (!uic) return;
    if (uic->label_size >= EDITBOX_MAX) return;
    if (c < 32 || c > 126) return;

    uic->label[uic->label_size] = c;
    uic->label_size++;
    uic->label[uic->label_size] = '\0';
}

static void editbox_backspace(struct ui_component_d *uic)
{
    if (!uic || uic->label_size <= 0) return;
    uic->label_size--;
    uic->label[uic->label_size] = '\0';
}

static void editbox_clear(struct ui_component_d *uic)
{
    if (!uic) return;
    uic->label[0] = '\0';
    uic->label_size = 0;
}

// ----------------------------------------------------
// Drawing helpers
// ----------------------------------------------------
static void 
run_fill_rect(long x, long y, long w, long h, unsigned int color)
{
    long x2, y2, yy, xx;
    long dw, dh;
    unsigned char *row;
    unsigned int c = (color & 0x00FFFFFF);
    unsigned char b = (unsigned char)( c        & 0xFF);
    unsigned char g = (unsigned char)((c >> 8)  & 0xFF);
    unsigned char r = (unsigned char)((c >> 16) & 0xFF);

    if (!dc00 || !dc00->data || w <= 0 || h <= 0)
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

static void draw_button_frame(int button_id)
{
    struct button_info_d *b = NULL;
    unsigned int color = FRAME_NONE_COLOR;
    long x, y, w, h, t = FRAME_THICKNESS;

    if (button_id == BTN_RUN)   b = &BtnRun;
    if (button_id == BTN_CLEAR) b = &BtnClear;
    if (!b || !dc00) return;

    if (button_id == __focus_button_id)
        color = FRAME_FOCUS_COLOR;
    if (button_id == __hover_button_id)
        color = FRAME_HOVER_COLOR;

    x = (long) b->left   - t;
    y = (long) b->top    - t;
    w = (long) b->width  + (t * 2);
    h = (long) b->height + (t * 2);

    run_fill_rect(x,         y,         w, t,         color);
    run_fill_rect(x,         y + h - t, w, t,         color);
    run_fill_rect(x,         y + t,     t, h - (t*2), color);
    run_fill_rect(x + w - t, y + t,     t, h - (t*2), color);
}

static void set_hover(int button_id)
{
    int old = __hover_button_id;
    if (button_id == old) return;
    __hover_button_id = button_id;
    draw_button_frame(old);
    draw_button_frame(button_id);
}

static void move_focus(int delta)
{
    int old = __focus_button_id;
    int n = old + delta;

    if (n < BTN_RUN)   n = BTN_CLEAR;
    if (n > BTN_CLEAR) n = BTN_RUN;

    __focus_button_id = n;
    draw_button_frame(old);
    draw_button_frame(n);
}

// ----------------------------------------------------
// Footer feedback
// ----------------------------------------------------
static void set_footer(const char *msg)
{
    size_t n;
    if (!uic_footer || !dc00 || uic_footer->magic != 1234)
        return;

    n = strlen(msg);
    if (n >= sizeof(uic_footer->label))
        n = sizeof(uic_footer->label) - 1;

    memcpy(uic_footer->label, msg, n);
    uic_footer->label[n] = '\0';
    uic_footer->label_size = (int) n;

    libgui_redraw_ui_component(uic_footer, dc00);
}

// ----------------------------------------------------
// Launch logic
// ----------------------------------------------------
static void do_run(void)
{
    char cmd[256];
    size_t len;

    if (!uic_editbox) return;

    len = (size_t) uic_editbox->label_size;
    if (len == 0) {
        set_footer("Empty command");
        return;
    }

    if (len >= sizeof(cmd) - 1)
        len = sizeof(cmd) - 1;

    memcpy(cmd, uic_editbox->label, len);
    cmd[len] = '\0';

    // Very simple convenience: if the user forgot ".bin", add it
    if (len < 4 || strcmp(cmd + len - 4, ".bin") != 0) {
        if (len + 4 < sizeof(cmd)) {
            memcpy(cmd + len, ".bin", 4);
            cmd[len + 4] = '\0';
        }
    }

    RUN_LOG("RUN: launching '%s'\n", cmd);
    set_footer(cmd);

    rtl_clone_and_execute(cmd);
}

// ----------------------------------------------------
// Button visual helpers
// ----------------------------------------------------
static void on_button_pressed(int button_id)
{
    if (button_id == BTN_RUN)
        libgui_on_button_pressed(uic_btn_run, dc00);
    else if (button_id == BTN_CLEAR)
        libgui_on_button_pressed(uic_btn_clear, dc00);
}

static void on_button_released(int button_id)
{
    if (button_id == BTN_RUN)
        libgui_on_button_released(uic_btn_run, dc00);
    else if (button_id == BTN_CLEAR)
        libgui_on_button_released(uic_btn_clear, dc00);
}

static void on_button_clicked(int button_id)
{
    if (button_id == BTN_RUN) {
        do_run();
    }
    else if (button_id == BTN_CLEAR) {
        editbox_clear(uic_editbox);
        libgui_set_ui_component_status(uic_editbox, BS_FOCUS);
        libgui_redraw_ui_component(uic_editbox, dc00);
        set_footer("Cleared");
    }
}

// ----------------------------------------------------
// Hit testing
// ----------------------------------------------------
static int __hit_test_button(unsigned long mx, unsigned long my)
{
    if (mx >= BtnRun.left && mx < BtnRun.left + BtnRun.width &&
        my >= BtnRun.top  && my < BtnRun.top  + BtnRun.height)
        return BTN_RUN;

    if (mx >= BtnClear.left && mx < BtnClear.left + BtnClear.width &&
        my >= BtnClear.top  && my < BtnClear.top  + BtnClear.height)
        return BTN_CLEAR;

    return -1;
}

// ----------------------------------------------------
// Layout
// ----------------------------------------------------
static void layout_controls(struct gws_window_info_d *wi)
{
    unsigned long cx = wi->cr_width  / 2;
    unsigned long cy = wi->cr_height / 2;

    // Editbox - large and centered
    unsigned long eb_w = wi->cr_width - 80;
    unsigned long eb_h = 40;
    if (eb_w < 220) eb_w = 220;

    unsigned long eb_x = (wi->cr_width - eb_w) / 2;
    unsigned long eb_y = cy - 60;

    // Buttons under the editbox
    unsigned long btn_w = 110;
    unsigned long btn_h = 32;
    unsigned long gap   = 20;

    BtnRun.button_id = BTN_RUN;
    BtnRun.width  = btn_w;
    BtnRun.height = btn_h;
    BtnRun.left   = cx - btn_w - gap/2;
    BtnRun.top    = eb_y + eb_h + 24;

    BtnClear.button_id = BTN_CLEAR;
    BtnClear.width  = btn_w;
    BtnClear.height = btn_h;
    BtnClear.left   = cx + gap/2;
    BtnClear.top    = eb_y + eb_h + 24;

    // Absolute (not strictly needed yet)
    BtnRun.absolute_left   = wi->left + wi->cr_left + BtnRun.left;
    BtnRun.absolute_top    = wi->top  + wi->cr_top  + BtnRun.top;
    BtnClear.absolute_left = wi->left + wi->cr_left + BtnClear.left;
    BtnClear.absolute_top  = wi->top  + wi->cr_top  + BtnClear.top;

    // Apply to components
    if (uic_editbox) {
        libgui_set_ui_component_position(uic_editbox, eb_x, eb_y);
        libgui_set_ui_component_dimension(uic_editbox, eb_w, eb_h);
        libgui_set_ui_component_status(uic_editbox, BS_FOCUS);
    }

    if (uic_btn_run) {
        libgui_set_ui_component_position(uic_btn_run, BtnRun.left, BtnRun.top);
        libgui_set_ui_component_dimension(uic_btn_run, BtnRun.width, BtnRun.height);
        libgui_set_ui_component_flags(uic_btn_run, 0x0001 | 0x0002);
    }

    if (uic_btn_clear) {
        libgui_set_ui_component_position(uic_btn_clear, BtnClear.left, BtnClear.top);
        libgui_set_ui_component_dimension(uic_btn_clear, BtnClear.width, BtnClear.height);
        libgui_set_ui_component_flags(uic_btn_clear, 0x0001 | 0x0002);
    }

    if (uic_footer) {
        libgui_set_ui_component_position(uic_footer, 0, wi->cr_height - 24);
        libgui_set_ui_component_dimension(uic_footer, wi->cr_width, 24);
        libgui_set_ui_component_flags(uic_footer, 0x0001 | 0x0002);
    }

    if (uic_title) {
        libgui_set_ui_component_position(uic_title, 16, 12);
        libgui_set_ui_component_dimension(uic_title, wi->cr_width - 32, 28);
        libgui_set_ui_component_flags(uic_title, 0x0001);
    }
}

static void update_children(int fd)
{
    struct gws_window_info_d wi;
    gws_get_window_info(fd, main_window, &wi);

    if (!dc00) return;

    // Background
    run_fill_rect(0, 0, wi.cr_width, wi.cr_height, COLOR_WHITE);

    layout_controls(&wi);

    // Redraw everything
    if (uic_title)   libgui_redraw_ui_component(uic_title, dc00);
    if (uic_editbox) libgui_redraw_ui_component(uic_editbox, dc00);
    if (uic_btn_run) libgui_redraw_ui_component(uic_btn_run, dc00);
    if (uic_btn_clear) libgui_redraw_ui_component(uic_btn_clear, dc00);
    if (uic_footer)  libgui_redraw_ui_component(uic_footer, dc00);

    // Frames on top
    draw_button_frame(BTN_RUN);
    draw_button_frame(BTN_CLEAR);
}

// ----------------------------------------------------
// Event procedure
// ----------------------------------------------------
static int 
runProcedure(
    int fd,
    int event_window,
    int event_type,
    unsigned long long1,
    unsigned long long2)
{
    int ButtonId = -1;

    if (fd < 0 || event_type < 0)
        return -1;

    switch (event_type) {

    case 0:
        return 0;

    case MSG_PAINT:
        update_children(fd);
        return 0;

    // ------------------------------------------------
    // Keyboard
    // ------------------------------------------------
    case MSG_KEYDOWN:
    {
        int key = (int) long1;

        // Quit
        if (key == 'Q' || key == 'q') {
            // Only quit if the editbox is empty (so user can still type 'q')
            if (uic_editbox && uic_editbox->label_size == 0) {
                isTimeToQuit = TRUE;
                return 0;
            }
        }

        // Typing into the editbox (always focused in this demo)
        if (key >= 32 && key <= 126) {
            editbox_append_char(uic_editbox, (char) key);
            libgui_redraw_ui_component(uic_editbox, dc00);
            return 0;
        }

        switch (key) {
        case 0x08: // Backspace
        case VK_BACKSPACE:
            editbox_backspace(uic_editbox);
            libgui_redraw_ui_component(uic_editbox, dc00);
            break;

        case VK_ESCAPE:
            editbox_clear(uic_editbox);
            libgui_redraw_ui_component(uic_editbox, dc00);
            set_footer("Cleared");
            break;

        case VK_RETURN:
            // Visual press on the focused button
            if (__focus_button_id > 0 && __key_pressed_id != __focus_button_id) {
                __key_pressed_id = __focus_button_id;
                on_button_pressed(__focus_button_id);
            }
            break;
        }
        return 0;
    }

    case MSG_KEYUP:
    {
        int key = (int) long1;

        if (key == VK_RETURN) {
            if (__key_pressed_id > 0) {
                on_button_released(__key_pressed_id);
                on_button_clicked(__key_pressed_id);
                __key_pressed_id = -1;
            }
        }
        return 0;
    }

    case MSG_SYSKEYDOWN:
        switch (long1) {
        case VK_ARROW_LEFT:
            move_focus(-1);
            return 0;
        case VK_ARROW_RIGHT:
            move_focus(+1);
            return 0;
        case VK_F5:          // quick run
            do_run();
            return 0;
        }
        break;

    // ------------------------------------------------
    // Mouse
    // ------------------------------------------------
    case MSG_MOUSEMOVE:
        ButtonId = __hit_test_button(long1, long2);
        set_hover(ButtonId);
        return 0;

    case MSG_MOUSEPRESSED:
        ButtonId = __hit_test_button(last_x, last_y);
        if (ButtonId < 0)
            ButtonId = __hover_button_id;

        __mouse_pressed_id = ButtonId;
        if (ButtonId > 0)
            on_button_pressed(ButtonId);
        return 0;

    case MSG_MOUSERELEASED:
        if (__mouse_pressed_id > 0) {
            on_button_released(__mouse_pressed_id);

            ButtonId = __hit_test_button(last_x, last_y);
            if (ButtonId < 0)
                ButtonId = __hover_button_id;

            if (ButtonId == __mouse_pressed_id)
                on_button_clicked(ButtonId);

            __mouse_pressed_id = -1;
        }
        return 0;

    case MSG_CLOSE:
        isTimeToQuit = TRUE;
        return 0;

    default:
        return -1;
    }

    return -1;
}

// ----------------------------------------------------
// main
// ----------------------------------------------------
int main(int argc, char *argv[])
{
    const char *display_name = "display:name.0";
    int client_fd = -1;

    isTimeToQuit = FALSE;

    Display = gws_open_display(display_name);
    if (!Display) {
        printf("run: could not open display\n");
        return EXIT_FAILURE;
    }

    client_fd = Display->fd;
    if (client_fd <= 0) {
        printf("run: invalid fd\n");
        return EXIT_FAILURE;
    }

    // Library
    if (libgui_initialize() < 0) {
        printf("run: libgui_initialize failed\n");
        return EXIT_FAILURE;
    }

    // Screen
    unsigned long screen_w = gws_get_system_metrics(1);
    unsigned long screen_h = gws_get_system_metrics(2);

    unsigned long win_w = screen_w * 5 / 10;
    unsigned long win_h = screen_h * 5 / 10;
    unsigned long win_x = (screen_w - win_w) / 2;
    unsigned long win_y = (screen_h - win_h) / 2;

    main_window = gws_create_window(
        client_fd,
        WT_OVERLAPPED,
        WINDOW_STATUS_ACTIVE,
        WINDOW_STATE_NULL,
        "Run",
        win_x, win_y, win_w, win_h,
        0,
        WS_APP,
        COLOR_WHITE, COLOR_GRAY);

    if (main_window < 0) {
        printf("run: failed to create window\n");
        return EXIT_FAILURE;
    }

    // Window info + canvas
    struct gws_window_info_d wi;
    gws_get_window_info(client_fd, main_window, &wi);

    // Update wproxy (same as other apps)
    {
        unsigned long m[10];
        int mytid = gettid();
        m[0] = (unsigned long)(mytid & 0xFFFFFFFF);
        m[1] = wi.left;  m[2] = wi.top;
        m[3] = wi.width; m[4] = wi.height;
        m[5] = wi.cr_left; m[6] = wi.cr_top;
        m[7] = wi.cr_width; m[8] = wi.cr_height;
        sc80(48, &m[0], &m[0], &m[0]);
    }

    __sh_flags = (unsigned long) wi.sh_flags;

    dc00 = libgui_create_dc(
        wi.ca_canvas_base_address,
        wi.ca_canvas_width,
        wi.ca_canvas_height,
        wi.ca_canvas_bpp);

    if (!dc00) {
        printf("run: failed to create dc\n");
        return EXIT_FAILURE;
    }

    // ------------------------------------------------
    // Create components
    // ------------------------------------------------

    // Title
    uic_title = libgui_create_ui_component(
        dc00,
        UI_COMPONENT_LABEL,
        16, 12, 400, 28,
        "Type a program name and press Enter",
        0x0001);

    // The star: Editbox
    uic_editbox = libgui_create_ui_component(
        dc00,
        UI_COMPONENT_EDITBOX,
        40, 80, 360, 40,
        "power",                 // default suggestion
        0);

    if (!uic_editbox) {
        printf("run: failed to create editbox\n");
        return EXIT_FAILURE;
    }
    libgui_set_ui_component_status(uic_editbox, BS_FOCUS);

    // Run button
    uic_btn_run = libgui_create_ui_component(
        dc00,
        UI_COMPONENT_BUTTON,
        100, 150, 110, 32,
        "Run",
        0x0001 | 0x0002);

    // Clear button
    uic_btn_clear = libgui_create_ui_component(
        dc00,
        UI_COMPONENT_BUTTON,
        230, 150, 110, 32,
        "Clear",
        0x0001 | 0x0002);

    // Footer
    uic_footer = libgui_create_ui_component(
        dc00,
        UI_COMPONENT_FOOTER,
        0, wi.cr_height - 24, wi.cr_width, 24,
        "Ready",
        0x0001 | 0x0002);

    // Initial layout + paint
    update_children(client_fd);

    gws_set_active(client_fd, main_window);

    // ------------------------------------------------
    // Event loop (same style as Launch)
    // ------------------------------------------------
    while (1) {
        if (isTimeToQuit)
            break;

        // Shared flags (blit request from server)
        if (__sh_flags != 0) {
            char *flags_ptr = (char *) __sh_flags;
            if (*flags_ptr & 0x0008) {
                *flags_ptr &= ~0x0008;
                update_children(client_fd);
            }
        }

        // System events
        if (rtl_get_event() == TRUE) {
            last_x = (unsigned long) RTLEventBuffer[4];
            last_y = (unsigned long) RTLEventBuffer[5];

            runProcedure(
                client_fd,
                (int) RTLEventBuffer[0],
                (int) RTLEventBuffer[1],
                (unsigned long) RTLEventBuffer[2],
                (unsigned long) RTLEventBuffer[3]);

            RTLEventBuffer[1] = 0;
        }
    }

    // Cleanup
    if (main_window >= 0)
        gws_destroy_window(client_fd, main_window);
    if (client_fd > 0)
        close(client_fd);

    return EXIT_SUCCESS;
}

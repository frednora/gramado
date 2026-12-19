// main.c
// nesdesk.bin - 8-bit NES-style desktop / game-menu launcher
// for Gramado OS (ring 3 client)
//
// Aesthetic goals:
//   - Full-screen dark background (NES-like limited palette)
//   - Big chunky title
//   - Vertical selectable menu (keyboard first, mouse secondary)
//   - Simple selection highlight
//   - Retro-style uptime clock
//   - Same launch path as the classic taskbar
//
// Uses only existing client resources:
//   libgws, libgui, dccanvas, rtl_*, gws_*
//
// Created for fun and consolidation.

#include <types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <math.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <rtl/gramado.h>

#include <gws.h>
#include <libgui.h>

#include "theme.h"          // keep for compatibility (we override colors)

// ----------------------------------------------------
// Config
// ----------------------------------------------------

#define ND_DEBUG  0
#if ND_DEBUG
#define ND_LOG(...)  printf(__VA_ARGS__)
#else
#define ND_LOG(...)  ((void)0)
#endif

// Private tick message (same private range as the classic desktop)
#define ND_MSG_CLOCK_TICK   99600
#define ND_CLOCK_INTERVAL_MS  1000
#define ND_JIFFIES_PER_SECOND 1000

// NES-ish limited palette (RGB)
#define NES_BG          0x00101828   // deep blue-black
#define NES_PANEL       0x00203040
#define NES_TITLE       0x00F8D878   // warm yellow
#define NES_ITEM        0x00E0E0E0   // light gray
#define NES_ITEM_SEL    0x00F8F8F8   // almost white
#define NES_HIGHLIGHT   0x00F83800   // classic NES red-orange
#define NES_ACCENT      0x0030C0F8   // cyan
#define NES_DIM         0x00607080
#define NES_CLOCK       0x00A0E0A0   // soft green

// Layout
#define TITLE_H         72
#define MENU_TOP        110
#define ITEM_H          48
#define ITEM_GAP        10
#define ITEM_LEFT       80
#define ITEM_WIDTH      480
#define CLOCK_MARGIN    16

// ----------------------------------------------------
// Data
// ----------------------------------------------------

struct gws_display_d *Display;
struct dccanvas_d   *dc_main;

static int main_window = -1;
static int isTimeToQuit = FALSE;

static unsigned long screen_w = 0;
static unsigned long screen_h = 0;
static unsigned long cr_w = 0;
static unsigned long cr_h = 0;

static unsigned long __sh_flags = 0;

// Programs (same style as classic desktop)
struct app_entry_d
{
    const char *name;       // image name
    const char *label;      // menu text
};

static const struct app_entry_d AppList[] = {
    { "#power.bin",    "POWER"     },  // [0]
    { "#editor.bin",   "EDITOR"    },  // [1]
    { "#calc.bin",     "CALCULATOR"},  // [2]
    { "#paint.bin",    "PAINT"     },  // [3]
};

#define APP_COUNT  (int)(sizeof(AppList)/sizeof(AppList[0]))

// Selection
static int selected = 1;               // start on first real app
static int hover    = -1;

// Clock
static unsigned long clock_last_secs = (unsigned long)-1;
static char clock_text[12] = "00:00:00";

// Pointer
static unsigned long last_x = 0;
static unsigned long last_y = 0;

// ----------------------------------------------------
// Helpers
// ----------------------------------------------------

static void nd_fill_rect(
    struct dccanvas_d *dc,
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

    if ((void*)dc == NULL || (void*)dc->data == NULL)
        return;
    if (w <= 0 || h <= 0)
        return;

    dw = (long)dc->device_width;
    dh = (long)dc->device_height;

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
        row = (unsigned char *)dc->data + ((unsigned long)yy * dc->pitch);

        if (dc->bpp == 32)
        {
            unsigned int *p = (unsigned int *)(row + ((unsigned long)x << 2));
            for (xx = x; xx < x2; xx++)
                *p++ = c;
        }
        else if (dc->bpp == 24)
        {
            unsigned char *p = row + ((unsigned long)x * 3);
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

// Simple 8x8 blocky text (very limited, only uppercase + digits + space)
// This keeps us fully independent of any font server.
static void nd_draw_char(
    struct dccanvas_d *dc,
    long x, long y,
    char ch,
    unsigned int color,
    int scale )          // 1 = 8px, 2 = 16px, 3 = 24px...
{
    // Extremely minimal 5x7 font data for A-Z 0-9
    // (enough for the menu)
    static const unsigned char font5x7[][7] = {
        // space
        {0x00,0x00,0x00,0x00,0x00,0x00,0x00},
        // 0-9
        {0x1F,0x11,0x11,0x11,0x11,0x11,0x1F}, // 0
        {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // 1
        {0x1F,0x01,0x01,0x1F,0x10,0x10,0x1F}, // 2
        {0x1F,0x01,0x01,0x0F,0x01,0x01,0x1F}, // 3
        {0x11,0x11,0x11,0x1F,0x01,0x01,0x01}, // 4
        {0x1F,0x10,0x10,0x1F,0x01,0x01,0x1F}, // 5
        {0x1F,0x10,0x10,0x1F,0x11,0x11,0x1F}, // 6
        {0x1F,0x01,0x01,0x01,0x01,0x01,0x01}, // 7
        {0x1F,0x11,0x11,0x1F,0x11,0x11,0x1F}, // 8
        {0x1F,0x11,0x11,0x1F,0x01,0x01,0x1F}, // 9
        // A-Z
        {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, // A
        {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, // B
        {0x0F,0x10,0x10,0x10,0x10,0x10,0x0F}, // C
        {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}, // D
        {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, // E
        {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, // F
        {0x0F,0x10,0x10,0x13,0x11,0x11,0x0F}, // G
        {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, // H
        {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, // I
        {0x01,0x01,0x01,0x01,0x01,0x11,0x0E}, // J
        {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, // K
        {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, // L
        {0x11,0x1B,0x15,0x11,0x11,0x11,0x11}, // M
        {0x11,0x19,0x15,0x13,0x11,0x11,0x11}, // N
        {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, // O
        {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, // P
        {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, // Q
        {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, // R
        {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, // S
        {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, // T
        {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, // U
        {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, // V
        {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, // W
        {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, // X
        {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, // Y
        {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, // Z
    };

    int idx = -1;
    if (ch == ' ') idx = 0;
    else if (ch >= '0' && ch <= '9') idx = 1 + (ch - '0');
    else if (ch >= 'A' && ch <= 'Z') idx = 11 + (ch - 'A');
    else if (ch >= 'a' && ch <= 'z') idx = 11 + (ch - 'a');
    else return;

    if (idx < 0) return;

    int row, col;
    for (row = 0; row < 7; row++)
    {
        unsigned char bits = font5x7[idx][row];
        for (col = 0; col < 5; col++)
        {
            if (bits & (0x10 >> col))
            {
                nd_fill_rect(dc,
                    x + col * scale,
                    y + row * scale,
                    scale, scale,
                    color);
            }
        }
    }
}

static void nd_draw_text(
    struct dccanvas_d *dc,
    long x, long y,
    const char *text,
    unsigned int color,
    int scale )
{
    long cx = x;
    while (*text)
    {
        nd_draw_char(dc, cx, y, *text, color, scale);
        cx += (5 + 1) * scale;   // 5 pixels + 1 space
        text++;
    }
}

// ----------------------------------------------------
// Launch
// ----------------------------------------------------

static int do_launch(int index)
{
    char filename[32];
    int tid;

    if (index < 0 || index >= APP_COUNT)
        return -1;

    memset(filename, 0, sizeof(filename));
    strncpy(filename, AppList[index].name, sizeof(filename) - 1);

    tid = (int)rtl_clone_and_execute_return_tid(filename);
    if (tid <= 0)
    {
        ND_LOG("nesdesk: could not launch %s\n", filename);
        return -1;
    }
    return tid;
}

// ----------------------------------------------------
// Drawing
// ----------------------------------------------------

static void draw_background(void)
{
    if ((void*)dc_main == NULL)
        return;

    // Full client area
    nd_fill_rect(dc_main, 0, 0, cr_w, cr_h, NES_BG);

    // Subtle top bar
    nd_fill_rect(dc_main, 0, 0, cr_w, TITLE_H + 8, NES_PANEL);
}

static void draw_title(void)
{
    // Big centered title
    const char *title = "GRAMADO OS";
    int scale = 4; // 20 px high characters
    int text_w = (int)strlen(title) * (5 + 1) * scale;
    long x = (long)((cr_w - text_w) / 2);
    long y = 18;

    nd_draw_text(dc_main, x, y, title, NES_TITLE, scale);

    // Small subtitle
    const char *sub = "SELECT GAME";
    scale = 2;
    text_w = (int)strlen(sub) * (5 + 1) * scale;
    x = (long)((cr_w - text_w) / 2);
    y = 18 + 40;
    nd_draw_text(dc_main, x, y, sub, NES_ACCENT, scale);
}

static void draw_menu(void)
{
    int i;
    long y = MENU_TOP;
    int scale = 3; // nice big items

    for (i = 0; i < APP_COUNT; i++)
    {
        int is_sel = (i == selected);
        unsigned int bg  = is_sel ? NES_HIGHLIGHT : NES_PANEL;
        unsigned int fg  = is_sel ? NES_ITEM_SEL  : NES_ITEM;

        // Background bar
        nd_fill_rect(dc_main,
            ITEM_LEFT - 12, y - 6,
            ITEM_WIDTH + 24, ITEM_H,
            bg);

        // Label
        nd_draw_text(dc_main,
            ITEM_LEFT + 16, y + 8,
            AppList[i].label,
            fg, scale);

        // Small cursor arrow on the left when selected
        if (is_sel)
        {
            nd_draw_text(dc_main,
                ITEM_LEFT - 40, y + 8,
                ">", NES_TITLE, scale);
        }

        y += ITEM_H + ITEM_GAP;
    }
}

static void draw_clock(void)
{
    int scale = 2;
    int text_w = 8 * (5 + 1) * scale;
    long x = (long)(cr_w - text_w - CLOCK_MARGIN);
    long y = (long)(cr_h - 28);

    nd_fill_rect(dc_main, 
        0, screen_h - (TITLE_H + 8), 
        cr_w, TITLE_H + 8, 
        NES_PANEL );

    //nd_fill_rect(dc_main, 
    //    0, screen_h -28 -20, 
    //    cr_w, TITLE_H + 8, 
    //    NES_PANEL );

    nd_draw_text(dc_main, x, y, clock_text, NES_CLOCK, scale);
}

static void full_repaint(void)
{
    if ((void*)dc_main == NULL)
        return;

    draw_background();
    draw_title();
    draw_menu();
    draw_clock();
}

// ----------------------------------------------------
// Clock
// ----------------------------------------------------

static void clock_format(char *out, unsigned long secs)
{
    unsigned long hh = (secs / 3600) % 100;
    unsigned long mm = (secs / 60) % 60;
    unsigned long ss = secs % 60;

    out[0] = '0' + (hh / 10);
    out[1] = '0' + (hh % 10);
    out[2] = ':';
    out[3] = '0' + (mm / 10);
    out[4] = '0' + (mm % 10);
    out[5] = ':';
    out[6] = '0' + (ss / 10);
    out[7] = '0' + (ss % 10);
    out[8] = '\0';
}

static void clock_update(unsigned long jiffies, int force)
{
    unsigned long secs = jiffies / ND_JIFFIES_PER_SECOND;

    if (force != TRUE && secs == clock_last_secs)
        return;

    clock_last_secs = secs;
    clock_format(clock_text, secs);

// Only redraw the clock area (cheap)
// For simplicity we just do a full repaint for now
// (still very cheap because everything is direct fill)

    // full_repaint();
    draw_clock();
}

// ----------------------------------------------------
// Hit test (mouse)
// ----------------------------------------------------

static int hit_test(unsigned long mx, unsigned long my)
{
    int i;
    long y = MENU_TOP;

    for (i = 0; i < APP_COUNT; i++)
    {
        if (mx >= (unsigned long)(ITEM_LEFT - 12) &&
            mx <  (unsigned long)(ITEM_LEFT + ITEM_WIDTH + 12) &&
            my >= (unsigned long)(y - 6) &&
            my <  (unsigned long)(y - 6 + ITEM_H))
        {
            return i;
        }
        y += ITEM_H + ITEM_GAP;
    }
    return -1;
}

// ----------------------------------------------------
// Procedure
// ----------------------------------------------------

static int 
nesdeskProcedure(
    int fd,
    int event_window,
    int event_type,
    unsigned long long1,
    unsigned long long2 )
{
    int idx;

    if (fd < 0 || event_type <= 0)
        return -1;

    switch (event_type)
    {
        case MSG_PAINT:
            full_repaint();
            return 0;

        case ND_MSG_CLOCK_TICK:
            clock_update(long1, FALSE);
            return 0;

        case MSG_MOUSEMOVE:
            hover = hit_test(long1, long2);
            return 0;

        case MSG_MOUSEPRESSED:
            idx = hit_test(last_x, last_y);
            if (idx >= 0)
            {
                selected = idx;
                full_repaint();
            }
            return 0;

        case MSG_MOUSERELEASED:
            idx = hit_test(last_x, last_y);
            if (idx >= 0 && idx == selected)
            {
                do_launch(idx);
            }
            return 0;

        case MSG_KEYDOWN:
            // movement on keydown feels more responsive
            switch (long1)
            {
                case VK_ARROW_UP:
                    if (selected > 0)
                    {
                        selected--;
                        full_repaint();
                    }
                    break;

                case VK_ARROW_DOWN:
                    if (selected < APP_COUNT - 1)
                    {
                        selected++;
                        full_repaint();
                    }
                    break;

                case VK_RETURN:
                    do_launch(selected);
                    break;

                // quick launch 1-4
                case '1': do_launch(1); break;
                case '2': do_launch(2); break;
                case '3': do_launch(3); break;
                case '4': do_launch(0); break; // power

                default:
                    break;
            }
            return 0;

        case MSG_KEYUP:
            // nothing special for now
            return 0;

        case MSG_CLOSE:
            // This is the desktop. We do not quit easily.
            ND_LOG("nesdesk: close requested (ignored)\n");
            return 0;

        default:
            break;
    }

    return -1;
}

// ----------------------------------------------------
// Main
// ----------------------------------------------------

int main(int argc, char *argv[])
{
    const char *display_name = "display:name.0";
    int client_fd = -1;
    int status;

    // Initialize libgui
    status = (int)libgui_initialize();
    if (status < 0)
    {
        printf("nesdesk: libgui_initialize failed\n");
        exit(1);
    }

    // Open display
    Display = (struct gws_display_d *)gws_open_display(display_name);
    if ((void*)Display == NULL)
    {
        printf("nesdesk: cannot open display\n");
        exit(1);
    }

    client_fd = (int)Display->fd;
    if (client_fd <= 0)
    {
        printf("nesdesk: bad fd\n");
        exit(1);
    }

    // Screen size
    screen_w = gws_get_system_metrics(1);
    screen_h = gws_get_system_metrics(2);
    if (screen_w == 0 || screen_h == 0)
    {
        printf("nesdesk: bad metrics\n");
        exit(1);
    }

    // ------------------------------------------------
    // Create the single full-screen window
    // ------------------------------------------------
    unsigned long style = WS_APP | WS_DESKTOP;

    main_window = (int)gws_create_window(
        client_fd,
        WT_SIMPLE,
        WINDOW_STATUS_ACTIVE,
        WINDOW_STATE_NULL,
        "NesDesk",
        0, 0, screen_w, screen_h,
        0,
        style,
        NES_BG, NES_BG);

    if (main_window < 0){
        printf("nesdesk: cannot create window\n");
        exit(1);
    }
    gws_set_active(client_fd, main_window);


// #test

// =============================
// Update the wproxy structure that belongs to this thread.

    unsigned long m[10];
    int mytid = gettid();

    m[0] = (unsigned long) (mytid & 0xFFFFFFFF);

    // Frame/chrome rectangle
    m[1] = 0;
    m[2] = 0;
    m[3] = screen_w;
    m[4] = screen_h;

    // #ps: 
    // In the case of taskbar, frame and client are equal.
    // It means the offset for the client area is 0.

    // Client area rectangle
    m[5] = 0;
    m[6] = 0;
    m[7] = screen_w;
    m[8] = screen_h;

    sc80( 48, &m[0], &m[0], &m[0] );

// =============================
// Set this thread and its window as the system shell
// The taskbar.

    sc80(46, 0, 0, 0);


// -----------------------------------

    // Get window info / canvas
    struct gws_window_info_d wi;
    gws_get_window_info(client_fd, main_window, &wi);

    cr_w = wi.cr_width;
    cr_h = wi.cr_height;
    __sh_flags = (unsigned long)wi.sh_flags;

    dc_main = (struct dccanvas_d *)libgui_create_dc(
        wi.ca_canvas_base_address,
        wi.ca_canvas_width,
        wi.ca_canvas_height,
        wi.ca_canvas_bpp);

    if ((void*)dc_main == NULL)
    {
        printf("nesdesk: cannot create dc\n");
        exit(1);
    }

    // First paint
    selected = 1;
    clock_update((unsigned long)rtl_jiffies(), TRUE);
    full_repaint();

    // ------------------------------------------------
    // Main loop (same skeleton as the classic desktop)
    // ------------------------------------------------
    unsigned long MainLoopIntervalMS = 16;
    unsigned long start_jiffie, end_jiffie, delta_jiffie;
    unsigned long next_clock_jiffie = 0;

    isTimeToQuit = FALSE;

    while (1)
    {
        if (isTimeToQuit)
            break;

        start_jiffie = (unsigned long)rtl_jiffies();

        // Shared flag blit check
        if (__sh_flags != 0)
        {
            char *flags_ptr = (char *)__sh_flags;
            if (*flags_ptr & 0x0008)
            {
                *flags_ptr &= ~0x0008;
                full_repaint();
            }
        }

        // Input
        if (rtl_get_event() == TRUE)
        {
            last_x = (unsigned long)RTLEventBuffer[4];
            last_y = (unsigned long)RTLEventBuffer[5];

            nesdeskProcedure(
                client_fd,
                (int)RTLEventBuffer[0],
                (int)RTLEventBuffer[1],
                (unsigned long)RTLEventBuffer[2],
                (unsigned long)RTLEventBuffer[3]);

            RTLEventBuffer[1] = 0;
        }
        else
        {
            rtl_yield();
        }

        // Clock tick
        if (start_jiffie >= next_clock_jiffie)
        {
            next_clock_jiffie = start_jiffie + ND_CLOCK_INTERVAL_MS;
            nesdeskProcedure(
                client_fd,
                main_window,
                ND_MSG_CLOCK_TICK,
                start_jiffie,
                0);
        }

        end_jiffie = rtl_jiffies();
        if (end_jiffie > start_jiffie)
        {
            delta_jiffie = end_jiffie - start_jiffie;
            if (delta_jiffie < MainLoopIntervalMS)
                rtl_yield();
        }
    }

    // Cleanup
    if (client_fd > 0)
        close(client_fd);

    return EXIT_SUCCESS;
}

//
// End of nesdesk
//


// main.c
// arcade.bin - 8-bit NES-era arcade launcher for Gramado OS
// Ring 3 client; single-file application.
//
// Uses the same client-side interfaces as nesdesk:
//   libgui, libgws, dccanvas, rtl_*, gws_*
//
// The design is an arcade title screen rather than a conventional desktop.

#include <types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <rtl/gramado.h>

#include <gws.h>
#include <libgui.h>

#include "theme.h"  // Kept for compatibility with the existing build.

#define ARCADE_DEBUG 0
#if ARCADE_DEBUG
#define ARCADE_LOG(...) printf(__VA_ARGS__)
#else
#define ARCADE_LOG(...) ((void)0)
#endif

#define ARCADE_MSG_CLOCK_TICK 99600
#define ARCADE_JIFFIES_PER_SECOND 1000
#define ARCADE_CLOCK_INTERVAL_MS 1000

/* Limited arcade palette: 0x00RRGGBB. */
#define C_BG          0x00081020
#define C_PANEL       0x00131F38
#define C_PANEL2      0x001B2B49
#define C_WHITE       0x00F4F0E8
#define C_MUTED       0x00899AB8
#define C_YELLOW      0x00F8D848
#define C_RED         0x00F83840
#define C_CYAN        0x0038D8F8
#define C_GREEN       0x0058E878
#define C_PURPLE      0x00B878F8
#define C_ORANGE      0x00F89838

#define HEADER_H      92
#define MENU_TOP      154
#define ITEM_H        42
#define ITEM_GAP      9
#define MENU_LEFT     64
#define MENU_WIDTH    440
#define FOOTER_H      46
#define SIDE_LEFT     560

struct gws_display_d *Display;
struct dccanvas_d *dc_main;

static int main_window = -1;
static unsigned long screen_w = 0;
static unsigned long screen_h = 0;
static unsigned long cr_w = 0;
static unsigned long cr_h = 0;
static unsigned long __sh_flags = 0;

static unsigned long last_x = 0;
static unsigned long last_y = 0;

struct arcade_entry_d
{
    const char *image;
    const char *label;
    const char *detail;
};

static const struct arcade_entry_d ArcadeList[] = {
    { "#editor.bin", "EDITOR",     "WRITE YOUR NEXT ADVENTURE" },
    { "#calc.bin",   "CALCULATOR", "DO THE MATH, PLAYER ONE"   },
    { "#paint.bin",  "PAINT",      "MAKE PIXEL ART"            },
    { "#power.bin",  "POWER",      "SYSTEM POWER OPTIONS"      }
};

#define ARCADE_COUNT ((int)(sizeof(ArcadeList) / sizeof(ArcadeList[0])))

static int selected = 0;
static int hover = -1;
static unsigned long clock_last_secs = (unsigned long)-1;
static char clock_text[9] = "00:00:00";
static unsigned long frame_count = 0;

/* ------------------------------------------------------------------ */
/* Low-level drawing                                                   */
/* ------------------------------------------------------------------ */

static void arcade_fill_rect(
    struct dccanvas_d *dc,
    long x, long y, long w, long h,
    unsigned int color)
{
    long x2, y2, yy, xx;
    long dw, dh;
    unsigned char *row;
    unsigned int c = color & 0x00FFFFFF;
    unsigned char b = (unsigned char)(c & 0xFF);
    unsigned char g = (unsigned char)((c >> 8) & 0xFF);
    unsigned char r = (unsigned char)((c >> 16) & 0xFF);

    if ((void *) dc == NULL || (void *) dc->data == NULL)
        return;
    if (w <= 0 || h <= 0)
        return;

    dw = (long) dc->device_width;
    dh = (long) dc->device_height;

    x2 = x + w;
    y2 = y + h;

    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x2 > dw) x2 = dw;
    if (y2 > dh) y2 = dh;
    if (x >= x2 || y >= y2)
        return;

    for (yy = y; yy < y2; yy++)
    {
        row = (unsigned char *) dc->data +
              ((unsigned long) yy * dc->pitch);

        if (dc->bpp == 32)
        {
            unsigned int *p =
                (unsigned int *)(row + ((unsigned long)x << 2));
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

static void arcade_draw_char(
    struct dccanvas_d *dc,
    long x, long y, char ch,
    unsigned int color, int scale)
{
    /* Glyph order: space, digits 0-9, uppercase A-Z, punctuation. */
    static const unsigned char glyphs[][7] = {
        {0,0,0,0,0,0,0},                         /* space */
        {14,17,19,21,25,17,14},                  /* 0 */
        {4,12,4,4,4,4,14},                       /* 1 */
        {14,17,1,2,4,8,31},                      /* 2 */
        {30,1,1,14,1,1,30},                      /* 3 */
        {2,6,10,18,31,2,2},                      /* 4 */
        {31,16,16,30,1,1,30},                    /* 5 */
        {14,16,16,30,17,17,14},                  /* 6 */
        {31,1,2,4,8,8,8},                        /* 7 */
        {14,17,17,14,17,17,14},                  /* 8 */
        {14,17,17,15,1,1,14},                    /* 9 */
        {14,17,17,31,17,17,17},                  /* A */
        {30,17,17,30,17,17,30},                  /* B */
        {15,16,16,16,16,16,15},                  /* C */
        {30,17,17,17,17,17,30},                  /* D */
        {31,16,16,30,16,16,31},                  /* E */
        {31,16,16,30,16,16,16},                  /* F */
        {15,16,16,19,17,17,15},                  /* G */
        {17,17,17,31,17,17,17},                  /* H */
        {14,4,4,4,4,4,14},                       /* I */
        {7,2,2,2,2,18,12},                       /* J */
        {17,18,20,24,20,18,17},                  /* K */
        {16,16,16,16,16,16,31},                  /* L */
        {17,27,21,21,17,17,17},                  /* M */
        {17,25,21,19,17,17,17},                  /* N */
        {14,17,17,17,17,17,14},                  /* O */
        {30,17,17,30,16,16,16},                  /* P */
        {14,17,17,17,21,18,13},                  /* Q */
        {30,17,17,30,20,18,17},                  /* R */
        {15,16,16,14,1,1,30},                    /* S */
        {31,4,4,4,4,4,4},                        /* T */
        {17,17,17,17,17,17,14},                  /* U */
        {17,17,17,17,17,10,4},                   /* V */
        {17,17,17,21,21,21,10},                  /* W */
        {17,17,10,4,10,17,17},                   /* X */
        {17,17,10,4,4,4,4},                      /* Y */
        {31,1,2,4,8,16,31},                      /* Z */
        {0,4,4,31,4,4,0},                        /* + */
        {0,0,0,31,0,0,0},                        /* - */
        {0,0,0,0,0,12,12},                      /* . */
        {0,0,0,0,0,4,8},                        /* , */
        {0,4,4,0,4,4,0},                        /* : */
        {0,4,8,16,8,4,0},                       /* < */
        {0,4,2,1,2,4,0},                        /* > */
        {0,0,0,31,0,0,0},                       /* = */
        {14,17,1,2,4,0,4}                       /* ? */
    };

    int idx = -1;
    int row, col;

    if (ch == ' ') idx = 0;
    else if (ch >= '0' && ch <= '9') idx = 1 + ch - '0';
    else if (ch >= 'A' && ch <= 'Z') idx = 11 + ch - 'A';
    else if (ch >= 'a' && ch <= 'z') idx = 11 + ch - 'a';
    else if (ch == '+') idx = 37;
    else if (ch == '-') idx = 38;
    else if (ch == '.') idx = 39;
    else if (ch == ',') idx = 40;
    else if (ch == ':') idx = 41;
    else if (ch == '<') idx = 42;
    else if (ch == '>') idx = 43;
    else if (ch == '=') idx = 44;
    else if (ch == '?') idx = 45;

    if (idx < 0)
        return;

    for (row = 0; row < 7; row++)
    {
        unsigned char bits = glyphs[idx][row];
        for (col = 0; col < 5; col++)
        {
            if (bits & (0x10 >> col))
                arcade_fill_rect(dc,
                    x + col * scale, y + row * scale,
                    scale, scale, color);
        }
    }
}

static void arcade_draw_text(
    struct dccanvas_d *dc,
    long x, long y, const char *s,
    unsigned int color, int scale)
{
    long cx = x;
    if (s == NULL)
        return;
    while (*s)
    {
        arcade_draw_char(dc, cx, y, *s, color, scale);
        cx += 6 * scale;
        s++;
    }
}

static void arcade_draw_centered(
    const char *s, long y, unsigned int color, int scale)
{
    long w;
    if (s == NULL)
        return;
    w = (long)strlen(s) * 6 * scale;
    arcade_draw_text(dc_main, ((long)cr_w - w) / 2, y, s, color, scale);
}

/* ------------------------------------------------------------------ */
/* Screen design                                                       */
/* ------------------------------------------------------------------ */

static void draw_starfield(void)
{
    static const unsigned short stars[][2] = {
        {18,22},{91,41},{164,18},{233,55},{317,27},{405,47},
        {493,16},{574,59},{655,30},{729,45},{811,18},{893,52},
        {42,91},{143,77},{270,95},{367,82},{468,103},{602,86},
        {702,98},{844,78},{947,105},{58,132},{211,121},{386,139},
        {536,124},{764,133},{917,146}
    };
    unsigned long i;
    long x, y;
    unsigned int c;

    for (i = 0; i < sizeof(stars) / sizeof(stars[0]); i++)
    {
        x = (long)stars[i][0] % (cr_w > 0 ? (long)cr_w : 1);
        y = (long)stars[i][1] % (cr_h > 0 ? (long)cr_h : 1);
        c = ((i + frame_count / 8) % 4 == 0) ? C_CYAN : C_MUTED;
        arcade_fill_rect(dc_main, x, y, 2, 2, c);
    }
}

static void draw_logo(void)
{
    /* Pixel-art badge behind the title. */
    long cx = (long)cr_w / 2;

    arcade_fill_rect(dc_main, cx - 174, 17, 348, 55, C_RED);
    arcade_fill_rect(dc_main, cx - 166, 23, 332, 43, C_YELLOW);
    arcade_fill_rect(dc_main, cx - 158, 29, 316, 31, C_PANEL);
    arcade_draw_centered("GRAMADO", 31, C_YELLOW, 4);
    arcade_draw_centered("8 BIT ARCADE", 79, C_CYAN, 2);
}

static void draw_menu(void)
{
    int i;
    long y = MENU_TOP;

    for (i = 0; i < ARCADE_COUNT; i++)
    {
        unsigned int bg = C_PANEL;
        unsigned int fg = C_WHITE;

        if (i == selected)
        {
            bg = C_RED;
            fg = C_WHITE;
        }
        else if (i == hover)
        {
            bg = C_PANEL2;
            fg = C_YELLOW;
        }

        arcade_fill_rect(dc_main, MENU_LEFT - 8, y,
                         MENU_WIDTH, ITEM_H, bg);
        arcade_fill_rect(dc_main, MENU_LEFT - 8, y,
                         5, ITEM_H, (i == selected) ? C_YELLOW : C_CYAN);

        if (i == selected)
            arcade_draw_text(dc_main, MENU_LEFT + 8, y + 12,
                             ">", C_YELLOW, 2);

        /* Keep the large label and small subtitle on separate lines. */
        arcade_draw_text(dc_main, MENU_LEFT + 30, y + 5,
                         ArcadeList[i].label, fg, 3);
        arcade_draw_text(dc_main, MENU_LEFT + 30, y + 28,
                         ArcadeList[i].detail, C_WHITE, 1);

        y += ITEM_H + ITEM_GAP;
    }
}

static void draw_side_panel(void)
{
    long x = (long)cr_w - 250;
    long y = MENU_TOP;

    if (x < MENU_LEFT + MENU_WIDTH + 16)
        return;

    arcade_fill_rect(dc_main, x, y, 210, 196, C_PANEL);
    arcade_fill_rect(dc_main, x, y, 210, 5, C_CYAN);
    arcade_draw_text(dc_main, x + 16, y + 20, "PLAYER 1", C_YELLOW, 2);

    /* A chunky pixel spaceship. */
    arcade_fill_rect(dc_main, x + 88, y + 61, 34, 8, C_WHITE);
    arcade_fill_rect(dc_main, x + 78, y + 69, 54, 8, C_CYAN);
    arcade_fill_rect(dc_main, x + 68, y + 77, 74, 8, C_CYAN);
    arcade_fill_rect(dc_main, x + 84, y + 85, 42, 8, C_WHITE);
    arcade_fill_rect(dc_main, x + 92, y + 93, 26, 8, C_RED);
    arcade_fill_rect(dc_main, x + 76, y + 101, 10, 12, C_ORANGE);
    arcade_fill_rect(dc_main, x + 130, y + 101, 10, 12, C_ORANGE);

    arcade_draw_text(dc_main, x + 16, y + 136, "READY", C_GREEN, 2);
    arcade_draw_text(dc_main, x + 16, y + 166, "INSERT COIN", C_MUTED, 1);
}

static void draw_footer(void)
{
    long y = (long)cr_h - FOOTER_H;
    /* 8 characters * 6 pixels * scale 2, plus a 16-pixel margin. */
    long clock_x = (long)cr_w - 112;

    arcade_fill_rect(dc_main, 0, y, cr_w, FOOTER_H, C_PANEL);
    arcade_fill_rect(dc_main, 0, y, cr_w, 3, C_CYAN);
    arcade_draw_text(dc_main, 16, y + 17,
                     "ARROWS MOVE   ENTER START", C_WHITE, 1);
    arcade_draw_text(dc_main, clock_x, y + 14,
                     clock_text, C_GREEN, 2);
}

static void full_repaint(void)
{
    if ((void *)dc_main == NULL)
        return;

    arcade_fill_rect(dc_main, 0, 0, cr_w, cr_h, C_BG);
    draw_starfield();
    draw_logo();
    draw_menu();
    draw_side_panel();
    draw_footer();
}

/* ------------------------------------------------------------------ */
/* Application launch and clock                                        */
/* ------------------------------------------------------------------ */

static int do_launch(int index)
{
    char filename[32];
    int tid;

    if (index < 0 || index >= ARCADE_COUNT)
        return -1;

    memset(filename, 0, sizeof(filename));
    strncpy(filename, ArcadeList[index].image, sizeof(filename) - 1);

    tid = (int) rtl_clone_and_execute_return_tid(filename);
    if (tid <= 0)
    {
        ARCADE_LOG("arcade: could not launch %s\n", filename);
        return -1;
    }
    return tid;
}

static void clock_format(char *out, unsigned long secs)
{
    unsigned long hh = (secs / 3600) % 100;
    unsigned long mm = (secs / 60) % 60;
    unsigned long ss = secs % 60;

    out[0] = (char)('0' + hh / 10);
    out[1] = (char)('0' + hh % 10);
    out[2] = ':';
    out[3] = (char)('0' + mm / 10);
    out[4] = (char)('0' + mm % 10);
    out[5] = ':';
    out[6] = (char)('0' + ss / 10);
    out[7] = (char)('0' + ss % 10);
    out[8] = '\0';
}

static void clock_update(unsigned long jiffies, int force)
{
    unsigned long secs = jiffies / ARCADE_JIFFIES_PER_SECOND;

    if (force != TRUE && secs == clock_last_secs)
        return;

    clock_last_secs = secs;
    clock_format(clock_text, secs);
    draw_footer();
}

/* ------------------------------------------------------------------ */
/* Input                                                                */
/* ------------------------------------------------------------------ */

static int hit_test(unsigned long mx, unsigned long my)
{
    int i;
    long y = MENU_TOP;

    for (i = 0; i < ARCADE_COUNT; i++)
    {
        if (mx >= (unsigned long)(MENU_LEFT - 8) &&
            mx < (unsigned long)(MENU_LEFT - 8 + MENU_WIDTH) &&
            my >= (unsigned long)y &&
            my < (unsigned long)(y + ITEM_H))
            return i;

        y += ITEM_H + ITEM_GAP;
    }
    return -1;
}

static int arcadeProcedure(
    int fd, int event_window, int event_type,
    unsigned long long1, unsigned long long2)
{
    int idx;
    (void) event_window;

    if (fd < 0 || event_type <= 0)
        return -1;

    switch (event_type)
    {
        case MSG_PAINT:
            full_repaint();
            return 0;

        case ARCADE_MSG_CLOCK_TICK:
            clock_update(long1, FALSE);
            return 0;

        case MSG_MOUSEMOVE:
            idx = hit_test(long1, long2);
            if (idx != hover)
            {
                hover = idx;
                full_repaint();
            }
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
                do_launch(idx);
            return 0;

        case MSG_KEYDOWN:
            switch (long1)
            {
                case VK_ARROW_UP:
                    if (selected > 0)
                        selected--;
                    else
                        selected = ARCADE_COUNT - 1;
                    full_repaint();
                    break;

                case VK_ARROW_DOWN:
                    if (selected < ARCADE_COUNT - 1)
                        selected++;
                    else
                        selected = 0;
                    full_repaint();
                    break;

                case VK_RETURN:
                    do_launch(selected);
                    break;

                case '1':
                    do_launch(0);
                    break;
                case '2':
                    do_launch(1);
                    break;
                case '3':
                    do_launch(2);
                    break;
                case '4':
                    do_launch(3);
                    break;

                default:
                    break;
            }
            return 0;

        case MSG_CLOSE:
            ARCADE_LOG("arcade: close requested (ignored)\n");
            return 0;

        default:
            break;
    }

    return -1;
}

/* ------------------------------------------------------------------ */
/* Main                                                                 */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    const char *display_name = "display:name.0";
    int client_fd = -1;
    int status;
    unsigned long style;
    unsigned long m[10];
    int mytid;
    struct gws_window_info_d wi;
    unsigned long main_loop_interval_ms = 16;
    unsigned long start_jiffie, end_jiffie, delta_jiffie;
    unsigned long next_clock_jiffie = 0;

    (void) argc;
    (void) argv;

    status = (int) libgui_initialize();
    if (status < 0)
    {
        printf("arcade: libgui_initialize failed\n");
        exit(1);
    }

    Display = (struct gws_display_d *) gws_open_display(display_name);
    if ((void *) Display == NULL)
    {
        printf("arcade: cannot open display\n");
        exit(1);
    }

    client_fd = (int) Display->fd;
    if (client_fd <= 0)
    {
        printf("arcade: bad fd\n");
        exit(1);
    }

    screen_w = gws_get_system_metrics(1);
    screen_h = gws_get_system_metrics(2);
    if (screen_w == 0 || screen_h == 0)
    {
        printf("arcade: bad screen metrics\n");
        exit(1);
    }

    style = WS_APP | WS_DESKTOP;
    main_window = (int) gws_create_window(
        client_fd,
        WT_SIMPLE,
        WINDOW_STATUS_ACTIVE,
        WINDOW_STATE_NULL,
        "Gramado 8-Bit Arcade",
        0, 0, screen_w, screen_h,
        0, style, C_BG, C_BG);

    if (main_window < 0)
    {
        printf("arcade: cannot create window\n");
        exit(1);
    }

    gws_set_active(client_fd, main_window);

    /* Register this thread's full-screen client rectangle. */
    mytid = gettid();
    m[0] = (unsigned long)(mytid & 0xFFFFFFFF);
    m[1] = 0;
    m[2] = 0;
    m[3] = screen_w;
    m[4] = screen_h;
    m[5] = 0;
    m[6] = 0;
    m[7] = screen_w;
    m[8] = screen_h;
    m[9] = 0;
    sc80(48, &m[0], &m[0], &m[0]);

    /* Preserve the shell registration convention used by NESDesk. */
    sc80(46, 0, 0, 0);

    memset(&wi, 0, sizeof(wi));
    gws_get_window_info(client_fd, main_window, &wi);

    cr_w = wi.cr_width;
    cr_h = wi.cr_height;
    __sh_flags = (unsigned long) wi.sh_flags;

    dc_main = (struct dccanvas_d *) libgui_create_dc(
        wi.ca_canvas_base_address,
        wi.ca_canvas_width,
        wi.ca_canvas_height,
        wi.ca_canvas_bpp);

    if ((void *) dc_main == NULL)
    {
        printf("arcade: cannot create dc\n");
        exit(1);
    }

    selected = 0;
    frame_count = 0;
    clock_update((unsigned long) rtl_jiffies(), TRUE);
    full_repaint();

    while (1)
    {
        start_jiffie = (unsigned long) rtl_jiffies();

        if (__sh_flags != 0)
        {
            char *flags_ptr = (char *) __sh_flags;
            if (*flags_ptr & 0x0008)
            {
                *flags_ptr &= ~0x0008;
                full_repaint();
            }
        }

        if (rtl_get_event() == TRUE)
        {
            last_x = (unsigned long) RTLEventBuffer[4];
            last_y = (unsigned long) RTLEventBuffer[5];

            arcadeProcedure(
                client_fd,
                (int) RTLEventBuffer[0],
                (int) RTLEventBuffer[1],
                (unsigned long) RTLEventBuffer[2],
                (unsigned long) RTLEventBuffer[3]);

            RTLEventBuffer[1] = 0;
        }
        else
        {
            rtl_yield();
        }

        if (start_jiffie >= next_clock_jiffie)
        {
            next_clock_jiffie =
                start_jiffie + ARCADE_CLOCK_INTERVAL_MS;

            arcadeProcedure(
                client_fd, main_window, ARCADE_MSG_CLOCK_TICK,
                start_jiffie, 0);

            frame_count++;
        }

        end_jiffie = (unsigned long) rtl_jiffies();
        if (end_jiffie > start_jiffie)
        {
            delta_jiffie = end_jiffie - start_jiffie;
            if (delta_jiffie < main_loop_interval_ms)
                rtl_yield();
        }
    }

    if (client_fd > 0)
        close(client_fd);

    return EXIT_SUCCESS;
}

/* End of arcade.bin */

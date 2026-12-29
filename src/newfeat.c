/* The port's own "New Features" submenu, styled as a full Options sub-screen like
   Audio / Graphics Detail. New items added later just extend the enum, row positions,
   draw() and step handler below. */
#include "newfeat.h"
#include "drive.h"
#include "fe.h"
#include "files.h"
#include "font.h"
#include "fsh.h"
#include "menu.h"
#include "sky.h"
#include "sound.h"
#include "video.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Page 0 items (0..9) + Page switcher (10); Page 1 items (0..8) + Page switcher (9). */
enum {
    NF_APPLY_ALL = 0,
    NF_CANCEL_ALL,
    NF_RESOLUTION,
    NF_EXTEND_SCREEN,
    NF_DISPLAY_MODE,
    NF_CAR_DIST,
    NF_SCENE_DIST,
    NF_FULL_MIRROR,
    NF_KEEP_DASH,
    NF_ALL_MIRROR,
    NF_PAGE_0,

    NF_IMPROVED_SKY = 0,
    NF_STEER_TURN,
    NF_STEER_RETURN,
    NF_OTHER_PHYSICS,
    NF_TRAFFIC,
    NF_MAX_POLICE,
    NF_POLICE_FREQ,
    NF_POLICE_SPEED,
    NF_POLICE_NATURAL,
    NF_PAGE_1,

    NF_DONE = 100,
    NF_CANCEL = 101
};

#define MAX_RES 64
#define STEER_BAR_X 334
#define STEER_BAR_MAX 0xb8
#define STEER_BAR_DEFAULT_POS 61

#define PAGE_ROW_Y 396

/* row y positions (30px spacing) */
static const int p0_y[11] = { 96, 126, 156, 186, 216, 246, 276, 306, 336, 366, PAGE_ROW_Y };
static const int p1_y[10] = { 96, 126, 156, 186, 216, 246, 276, 306, 336, PAGE_ROW_Y };

static fsh_file g_art;
static unsigned char g_clean_bg[640 * 480];

/* nearest palette entry in 0..253 (entries 254..255 are the mouse pointer's) */
static unsigned char pal_nearest(const unsigned char pal[768], int r, int g, int b)
{
    int best = 0;
    long best_d = 0x7fffffff;
    for (int i = 0; i < 254; i++) {
        long dr = r - pal[3 * i];
        long dg = g - pal[3 * i + 1];
        long db = b - pal[3 * i + 2];
        long d = 2 * dr * dr + 3 * dg * dg + db * db;
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return (unsigned char)best;
}

typedef struct { int x0, y0, x1, y1; } bg_rect;

static void patch_from_qfs(unsigned char out[640 * 480], const unsigned char base_pal[768],
                           const char *rel, const bg_rect *rects, int n_rects)
{
    char path[256];
    fsh_file f;
    shape bg;
    unsigned char pal[768], remap[256];

    snprintf(path, sizeof path, "%s/%s", art_dir(), rel);
    if (!fsh_load(&f, path) || !fsh_find(&f, "bgnd", &bg) || bg.w < 640 || bg.h < 480 ||
        !fsh_palette(&f, 0, pal)) {
        fsh_free(&f);
        return;
    }
    for (int i = 0; i < 256; i++)
        remap[i] = pal_nearest(base_pal, pal[3 * i], pal[3 * i + 1], pal[3 * i + 2]);
    for (int r = 0; r < n_rects; r++) {
        int x0 = rects[r].x0 < 0 ? 0 : rects[r].x0;
        int y0 = rects[r].y0 < 0 ? 0 : rects[r].y0;
        int x1 = rects[r].x1 > 640 ? 640 : rects[r].x1;
        int y1 = rects[r].y1 > 480 ? 480 : rects[r].y1;
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++)
                out[y * 640 + x] = remap[bg.pixels[y * bg.w + x]];
    }
    fsh_free(&f);
}

/* Clean the top-left title band (x=0..120, y=60..96) by selecting the most
   background-toned pixel across three screens with differently-colored titles
   (red/blue/green), then diffusing over the few remaining overlapping strokes. */
static void clean_title_band(unsigned char out[640 * 480], const unsigned char base_pal[768],
                             int in_race)
{
    static const char *const opt_src[3] = { "OPTION/OPTIONS.QFS", "OPTION/AUDIO.QFS", "OPTION/GRAPHICS.QFS" };
    static const char *const chk_src[3] = { "CHECK/CHKOPTS.QFS", "CHECK/CHKAUD.QFS", "CHECK/GRAPHICS.QFS" };
    const char *const *src = in_race ? chk_src : opt_src;
    enum { TW = 120, TH = 36, TY0 = 60 };
    unsigned char cand_rgb[3][TH * TW * 3];
    int loaded[3] = { 0, 0, 0 };
    unsigned char patch[TH * TW * 3], next_patch[TH * TW * 3];
    unsigned char dirty[TH * TW], next_dirty[TH * TW];

    for (int k = 0; k < 3; k++) {
        char path[256];
        fsh_file f;
        shape bg;
        unsigned char pal[768];
        snprintf(path, sizeof path, "%s/%s", art_dir(), src[k]);
        if (fsh_load(&f, path) && fsh_find(&f, "bgnd", &bg) && bg.w >= 640 && bg.h >= 480 &&
            fsh_palette(&f, 0, pal)) {
            for (int y = 0; y < TH; y++) {
                for (int x = 0; x < TW; x++) {
                    int idx = bg.pixels[(TY0 + y) * bg.w + x];
                    int o = (y * TW + x) * 3;
                    cand_rgb[k][o + 0] = pal[3 * idx + 0];
                    cand_rgb[k][o + 1] = pal[3 * idx + 1];
                    cand_rgb[k][o + 2] = pal[3 * idx + 2];
                }
            }
            loaded[k] = 1;
        }
        fsh_free(&f);
    }
    if (!loaded[0] && !loaded[1] && !loaded[2])
        return;

    for (int y = 0; y < TH; y++) {
        for (int x = 0; x < TW; x++) {
            int p = y * TW + x;
            int best_k = -1, best_err = 0x7fffffff;
            for (int k = 0; k < 3; k++) {
                if (!loaded[k])
                    continue;
                int r = cand_rgb[k][3 * p + 0];
                int g = cand_rgb[k][3 * p + 1];
                int b = cand_rgb[k][3 * p + 2];
                int err;
                if (!in_race) {
                    /* sepia: G ~= 0.85*R, B ~= 0.65*R */
                    err = abs(g * 100 - r * 85) + abs(b * 100 - r * 65);
                    if (r < 35)
                        err += 12000;
                } else {
                    /* teal: R ~= 0.65*G, B ~= 0.85*G */
                    err = abs(r * 100 - g * 65) + abs(b * 100 - g * 85);
                    if (g < 35)
                        err += 12000;
                }
                if (err < best_err) {
                    best_err = err;
                    best_k = k;
                }
            }
            patch[3 * p + 0] = cand_rgb[best_k][3 * p + 0];
            patch[3 * p + 1] = cand_rgb[best_k][3 * p + 1];
            patch[3 * p + 2] = cand_rgb[best_k][3 * p + 2];
            dirty[p] = best_err > 2800 ? 1 : 0;
        }
    }

    for (int pass = 0; pass < 16; pass++) {
        int any = 0;
        memcpy(next_patch, patch, sizeof patch);
        memcpy(next_dirty, dirty, sizeof dirty);
        for (int y = 0; y < TH; y++) {
            for (int x = 0; x < TW; x++) {
                int p = y * TW + x;
                if (!dirty[p])
                    continue;
                int sr = 0, sg = 0, sb = 0, cnt = 0;
                static const int dy[4] = { -1, 1, 0, 0 };
                static const int dx[4] = { 0, 0, -1, 1 };
                for (int d = 0; d < 4; d++) {
                    int ny = y + dy[d], nx = x + dx[d];
                    if (ny >= 0 && ny < TH && nx >= 0 && nx < TW && !dirty[ny * TW + nx]) {
                        int np = ny * TW + nx;
                        sr += patch[3 * np + 0];
                        sg += patch[3 * np + 1];
                        sb += patch[3 * np + 2];
                        cnt++;
                    }
                }
                if (cnt > 0) {
                    next_patch[3 * p + 0] = (unsigned char)(sr / cnt);
                    next_patch[3 * p + 1] = (unsigned char)(sg / cnt);
                    next_patch[3 * p + 2] = (unsigned char)(sb / cnt);
                    next_dirty[p] = 0;
                } else {
                    any = 1;
                }
            }
        }
        memcpy(patch, next_patch, sizeof patch);
        memcpy(dirty, next_dirty, sizeof dirty);
        if (!any)
            break;
    }

    for (int y = 0; y < TH; y++) {
        for (int x = 0; x < TW; x++) {
            int p = y * TW + x;
            out[(TY0 + y) * 640 + x] =
                pal_nearest(base_pal, patch[3 * p + 0], patch[3 * p + 1], patch[3 * p + 2]);
        }
    }
}

void fe_build_clean_bg(unsigned char out[640 * 480], const fsh_file *base,
                       const unsigned char base_pal[768], int in_race, int keep_title)
{
    shape bg;
    if (fsh_find(base, "bgnd", &bg) && bg.w >= 640 && bg.h >= 480) {
        for (int y = 0; y < 480; y++)
            memcpy(out + y * 640, bg.pixels + y * bg.w, 640);
    } else {
        memset(out, 0, 640 * 480);
    }

    if (!in_race) {
        static const bg_rect r_aud_title[] = { { 120, 60, 640, 96 }, { 74, 96, 250, 438 } };
        static const bg_rect r_aud_body[]  = { { 150, 60, 640, 96 }, { 74, 96, 250, 438 } };
        static const bg_rect r_chat[]      = { { 0, 96, 74, 438 } };
        static const bg_rect r_modconf[]   = {
            { 250, 96, 640, 438 },
            { 74, 164, 196, 192 },
            { 74, 365, 250, 374 },
            { 80, 103, 88, 133 }
        };
        static const bg_rect r_loadsave[]  = { { 74, 224, 102, 233 } };
        static const bg_rect r_graphics[]  = {
            { 74, 233, 102, 254 },
            { 74, 283, 152, 311 },
            { 74, 344, 250, 365 }
        };
        static const bg_rect r_options[]   = { { 74, 103, 77, 133 } };

        patch_from_qfs(out, base_pal, "OPTION/AUDIO.QFS",
                       keep_title ? r_aud_body : r_aud_title, 2);
        patch_from_qfs(out, base_pal, "OPTION/CHAT1.QFS", r_chat, 1);
        patch_from_qfs(out, base_pal, "OPTION/MODCONF.QFS", r_modconf, 4);
        patch_from_qfs(out, base_pal, "OPTION/LOADSAVE.QFS", r_loadsave, 1);
        patch_from_qfs(out, base_pal, "OPTION/GRAPHICS.QFS", r_graphics, 3);
        patch_from_qfs(out, base_pal, "OPTION/OPTIONS.QFS", r_options, 1);

        /* smooth the 4-pixel gap at x=77..80, y=103..133 */
        for (int y = 103; y < 133; y++) {
            int li = out[y * 640 + 76], ri = out[y * 640 + 81];
            for (int x = 77; x < 81; x++) {
                int t = x - 76;
                int r = (base_pal[3 * li + 0] * (5 - t) + base_pal[3 * ri + 0] * t) / 5;
                int g = (base_pal[3 * li + 1] * (5 - t) + base_pal[3 * ri + 1] * t) / 5;
                int b = (base_pal[3 * li + 2] * (5 - t) + base_pal[3 * ri + 2] * t) / 5;
                out[y * 640 + x] = pal_nearest(base_pal, r, g, b);
            }
        }
    } else {
        static const bg_rect r_chkopts[]  = { { 175, 96, 640, 438 } };
        static const bg_rect r_chkmenu[]  = { { 0, 96, 175, 438 } };
        static const bg_rect r_chkaud[]   = {
            { 120, 60, 640, 96 },
            { 175, 186, 216, 213 },
            { 175, 262, 204, 288 }
        };
        static const bg_rect r_chkgfx[]   = { { 175, 338, 192, 364 } };

        patch_from_qfs(out, base_pal, "CHECK/CHKOPTS.QFS", r_chkopts, 1);
        patch_from_qfs(out, base_pal, "CHECK/CHKMENU.QFS", r_chkmenu, 1);
        patch_from_qfs(out, base_pal, "CHECK/CHKAUD.QFS", r_chkaud, 3);
        patch_from_qfs(out, base_pal, "CHECK/GRAPHICS.QFS", r_chkgfx, 1);
    }

    if (!keep_title)
        clean_title_band(out, base_pal, in_race);
}

static void art(const char *name)
{
    shape s;
    if (fsh_find(&g_art, name, &s))
        fe_draw_shape(&s, 0);
}

static void draw_title(const char *s, int x, int y)
{
    text_style saved = g_text;
    text_colour(nearest_colour(0x000000));
    text_draw(&g_fe_font, s, x + 2, y + 2);
    text_draw(&g_fe_font, s, x + 3, y + 2);
    text_colour(nearest_colour(0x3898ff));
    text_draw(&g_fe_font, s, x, y);
    text_draw(&g_fe_font, s, x + 1, y);
    g_text = saved;
}

static int item_y(int page, int row)
{
    if (row == NF_DONE || row == NF_CANCEL)
        return 450;
    if (page == 0)
        return p0_y[row >= 0 && row < 11 ? row : 0];
    return p1_y[row >= 0 && row < 10 ? row : 0];
}

static int page_row_idx(int page)
{
    return page == 0 ? NF_PAGE_0 : NF_PAGE_1;
}

static void draw_row_y(int sel, int row, int y, const char *label, const char *val)
{
    fe_style(sel == row ? 1 : 0);
    fe_text(label, 6, y);
    if (val && *val)
        fe_text(val, 520 - text_width(&g_fe_font, val), y);
}

static int steer_bar_pos(int pct)
{
    if (pct < 10)
        pct = 10;
    else if (pct > 300)
        pct = 300;
    return (pct * STEER_BAR_MAX + 150) / 300;
}

static int steer_bar_val(int pos)
{
    if (pos < 0)
        pos = 0;
    else if (pos > STEER_BAR_MAX)
        pos = STEER_BAR_MAX;
    if (pos == STEER_BAR_DEFAULT_POS)
        return 100;
    int v = (pos * 300 + 92) / STEER_BAR_MAX;
    return v < 10 ? 10 : v > 300 ? 300 : v;
}

static void draw_bar_row(int sel, int row, int y, const char *label, const char *trough_name,
                         int pos, const char *suffix)
{
    shape bg, fill, lit;
    int bar_y = y + 2;

    fe_style(sel == row ? 1 : 0);
    fe_text(label, 6, y);

    if (!fsh_find(&g_art, trough_name, &bg) || !fsh_find(&g_art, "bar1", &fill))
        return;
    for (int sy = 0; sy < bg.h && sy < 17; sy++)
        for (int sx = 0; sx < bg.w && sx < 186; sx++)
            g_fb[(bar_y + sy) * g_fb_w + STEER_BAR_X + sx] = bg.pixels[sy * bg.w + sx];
    for (int sy = 0; sy < fill.h && sy < 17; sy++)
        for (int sx = 0; sx < fill.w; sx++) {
            int wx = pos - STEER_BAR_MAX + sx;
            if (wx >= 0 && wx < 186)
                g_fb[(bar_y + sy) * g_fb_w + STEER_BAR_X + wx] = fill.pixels[sy * fill.w + sx];
        }
    if (sel == row && fsh_find(&g_art, "mubl", &lit)) {
        lit.x += STEER_BAR_X - 0x132;
        lit.y += bar_y - 0x6a;
        fe_draw_shape(&lit, 1);
    }
    if (suffix)
        fe_text(suffix, STEER_BAR_X + 186 + 8, y);
}

static int bar_click_pos(int y, int *pos)
{
    int mx, my, p;
    int bar_y = y + 2;

    mouse_read(&mx, &my);
    if (mx < STEER_BAR_X - 16 || mx > STEER_BAR_X + 186 + 16 || my < bar_y - 4 || my > bar_y + 20)
        return 0;
    p = mx - STEER_BAR_X;
    p = p < 0 ? 0 : p > STEER_BAR_MAX ? STEER_BAR_MAX : p;
    if (*pos == p)
        return 0;
    *pos = p;
    return 1;
}

static int bar_click_val(int y, int *val)
{
    int mx, my, p, nv;
    int bar_y = y + 2;

    mouse_read(&mx, &my);
    if (mx < STEER_BAR_X - 16 || mx > STEER_BAR_X + 186 + 16 || my < bar_y - 4 || my > bar_y + 20)
        return 0;
    p = mx - STEER_BAR_X;
    p = p < 0 ? 0 : p > STEER_BAR_MAX ? STEER_BAR_MAX : p;
    nv = (p * 100 + STEER_BAR_MAX / 2) / STEER_BAR_MAX;
    if (p > 0 && nv == 0)
        nv = 1;
    if (nv == *val)
        return 0;
    *val = nv;
    return 1;
}

static int max_police_click(int y, int *val)
{
    int mx, my, p, nv;
    int bar_y = y + 2;

    mouse_read(&mx, &my);
    if (mx < STEER_BAR_X - 16 || mx > STEER_BAR_X + 186 + 16 || my < bar_y - 4 || my > bar_y + 20)
        return 0;
    p = mx - STEER_BAR_X;
    p = p < 0 ? 0 : p > STEER_BAR_MAX ? STEER_BAR_MAX : p;
    nv = (p * 10 + STEER_BAR_MAX / 2) / STEER_BAR_MAX;
    if (nv < 1)
        nv = 1;
    else if (nv > 10)
        nv = 10;
    if (nv == *val)
        return 0;
    *val = nv;
    return 1;
}

static int police_speed_pos(int pct)
{
    if (pct < 75)
        pct = 75;
    else if (pct > 200)
        pct = 200;
    return ((pct - 75) * STEER_BAR_MAX + 62) / 125;
}

static int police_speed_click(int y, int *pct)
{
    int mx, my, p, nv;
    int bar_y = y + 2;

    mouse_read(&mx, &my);
    if (mx < STEER_BAR_X - 16 || mx > STEER_BAR_X + 186 + 16 || my < bar_y - 4 || my > bar_y + 20)
        return 0;
    p = mx - STEER_BAR_X;
    p = p < 0 ? 0 : p > STEER_BAR_MAX ? STEER_BAR_MAX : p;
    if (p == 37)
        nv = 100;
    else {
        nv = 75 + (p * 125 + STEER_BAR_MAX / 2) / STEER_BAR_MAX;
        if (nv < 75)
            nv = 75;
        else if (nv > 200)
            nv = 200;
    }
    if (nv == *pct)
        return 0;
    *pct = nv;
    return 1;
}

static void draw(int page, int sel, const video_res *res_list, int n_res, int sel_res,
                 int sel_extend, int sel_full, int sel_car_dist, int sel_scene_dist,
                 int sel_other_phys, int sel_full_mirror, int sel_keep_dash, int sel_all_mirror,
                 int sel_improved_sky, int pos_steer_turn, int pos_steer_return, int sel_traffic,
                 int sel_max_police, int sel_police_freq, int sel_police_speed,
                 int sel_police_natural)
{
    static const char *const scene_labels[4] = { "Off", "2x", "3x", "4x" };
    char val[64], txt[16];

    for (int y = 0; y < 480 && y < g_fb_h; y++)
        memcpy(g_fb + y * g_fb_w, g_clean_bg + y * 640, 640);

    draw_title(page == 0 ? "New features (1/2)" : "New features (2/2)", 5, 63);

    if (page == 0) {
        if (n_res > 0) {
            if (res_list[sel_res].w == 0 || res_list[sel_res].h == 0)
                snprintf(val, sizeof val, "Original");
            else if (res_list[sel_res].is_4_3)
                snprintf(val, sizeof val, "%dx%d (4:3)", res_list[sel_res].w, res_list[sel_res].h);
            else
                snprintf(val, sizeof val, "%dx%d", res_list[sel_res].w, res_list[sel_res].h);
        } else {
            snprintf(val, sizeof val, "Original");
        }
        draw_row_y(sel, NF_APPLY_ALL, p0_y[NF_APPLY_ALL], "Apply all new features", "");
        draw_row_y(sel, NF_CANCEL_ALL, p0_y[NF_CANCEL_ALL], "Cancel all new features", "");
        draw_row_y(sel, NF_RESOLUTION, p0_y[NF_RESOLUTION], "Screen resolution", val);
        draw_row_y(sel, NF_EXTEND_SCREEN, p0_y[NF_EXTEND_SCREEN], "Widescreen", sel_extend ? "On" : "Off");
        draw_row_y(sel, NF_DISPLAY_MODE, p0_y[NF_DISPLAY_MODE], "Display mode", sel_full ? "Fullscreen" : "Windowed");
        draw_row_y(sel, NF_CAR_DIST, p0_y[NF_CAR_DIST], "Car draw distance", sel_car_dist ? "On" : "Off");
        draw_row_y(sel, NF_SCENE_DIST, p0_y[NF_SCENE_DIST], "Scene draw distance", scene_labels[sel_scene_dist & 3]);
        draw_row_y(sel, NF_FULL_MIRROR, p0_y[NF_FULL_MIRROR], "Full mirror view", sel_full_mirror ? "On" : "Off");
        draw_row_y(sel, NF_KEEP_DASH, p0_y[NF_KEEP_DASH], "Keep dashboard view", sel_keep_dash ? "On" : "Off");
        draw_row_y(sel, NF_ALL_MIRROR, p0_y[NF_ALL_MIRROR], "Mirror in all views", sel_all_mirror ? "On" : "Off");
        draw_row_y(sel, NF_PAGE_0, p0_y[NF_PAGE_0], "Page", "1 / 2  >");
    } else {
        draw_row_y(sel, NF_IMPROVED_SKY, p1_y[NF_IMPROVED_SKY], "Improved sky", sel_improved_sky ? "On" : "Off");
        draw_bar_row(sel, NF_STEER_TURN, p1_y[NF_STEER_TURN], "Steering turn speed", "mubm",
                     pos_steer_turn, 0);
        draw_bar_row(sel, NF_STEER_RETURN, p1_y[NF_STEER_RETURN], "Steering return speed", "mubm",
                     pos_steer_return, 0);
        draw_row_y(sel, NF_OTHER_PHYSICS, p1_y[NF_OTHER_PHYSICS], "Improved AI car physics", sel_other_phys ? "On" : "Off");
        if (sel_traffic <= 0)
            snprintf(txt, sizeof txt, "Off");
        else
            snprintf(txt, sizeof txt, "%d.%dx", sel_traffic / 10, sel_traffic % 10);
        draw_bar_row(sel, NF_TRAFFIC, p1_y[NF_TRAFFIC], "Traffic density", "mubm",
                     sel_traffic * STEER_BAR_MAX / 100, txt);
        snprintf(txt, sizeof txt, "%d", sel_max_police);
        draw_bar_row(sel, NF_MAX_POLICE, p1_y[NF_MAX_POLICE], "Maximum police cars", "mubm",
                     sel_max_police * STEER_BAR_MAX / 10, txt);
        if (sel_police_freq <= 0)
            snprintf(txt, sizeof txt, "Off");
        else
            snprintf(txt, sizeof txt, "%d.%dx", sel_police_freq / 10, sel_police_freq % 10);
        draw_bar_row(sel, NF_POLICE_FREQ, p1_y[NF_POLICE_FREQ], "Police frequency", "sebm",
                     sel_police_freq * STEER_BAR_MAX / 100, txt);
        snprintf(txt, sizeof txt, "%d.%02dx", sel_police_speed / 100, sel_police_speed % 100);
        draw_bar_row(sel, NF_POLICE_SPEED, p1_y[NF_POLICE_SPEED], "Police car speed", "sebm",
                     police_speed_pos(sel_police_speed), txt);
        draw_row_y(sel, NF_POLICE_NATURAL, p1_y[NF_POLICE_NATURAL], "Police PIT & Block",
                   sel_police_natural ? "On" : "Off");
        draw_row_y(sel, NF_PAGE_1, p1_y[NF_PAGE_1], "Page", "<  2 / 2");
    }

    if (sel == NF_DONE)
        art("donl");
    if (sel == NF_CANCEL)
        art("canl");
}

static void place(int page, int sel)
{
    int x = sel == NF_DONE ? 40 : sel == NF_CANCEL ? 565 : 240;
    int y = sel >= NF_DONE ? 450 : item_y(page, sel) + 11;
    mouse_place(x, y);
    fe_mouse_save();
}

static void save_all(const video_res *res_list, int n_res, int sel_res, int sel_extend,
                     int sel_full, int sel_car_dist, int sel_scene_dist, int sel_other_phys,
                     int sel_full_mirror, int sel_keep_dash, int sel_all_mirror,
                     int sel_improved_sky, int pos_steer_turn, int pos_steer_return,
                     int sel_traffic, int sel_max_police, int sel_police_freq,
                     int sel_police_speed, int sel_police_natural)
{
    int turn_v = steer_bar_val(pos_steer_turn);
    int ret_v = steer_bar_val(pos_steer_return);
    if (n_res > 0)
        video_set_resolution(res_list[sel_res].w, res_list[sel_res].h, sel_full);
    files_cfg_set("extend_screen", sel_extend);
    files_cfg_set("car_render_dist", sel_car_dist);
    files_cfg_set("scene_dist", sel_scene_dist);
    files_cfg_set("other_car_physics", sel_other_phys);
    files_cfg_set("full_mirror", sel_full_mirror);
    files_cfg_set("keep_dash", sel_keep_dash);
    files_cfg_set("mirror_all_cameras", sel_all_mirror);
    files_cfg_set("improved_sky", sel_improved_sky);
    sky_set_improved(sel_improved_sky);
    files_cfg_set("steer_turn_speed", turn_v);
    files_cfg_set("steer_return_speed", ret_v);
    files_cfg_set("traffic_density", sel_traffic);
    files_cfg_set("max_police", sel_max_police);
    files_cfg_set("police_freq", sel_police_freq);
    files_cfg_set("police_speed", sel_police_speed);
    files_cfg_set("police_natural_stop", sel_police_natural);
    drive_set_steer_speeds(turn_v, ret_v);
}

int fe_new_features(int in_race)
{
    unsigned char pal[768], black[768];
    char path[256];
    video_res res_list[MAX_RES];
    int n_res, cur_w, cur_h, cur_full;
    int sel_res = 0, sel_extend, sel_full, sel_car_dist, sel_scene_dist, sel_other_phys;
    int sel_full_mirror, sel_keep_dash, sel_all_mirror, sel_improved_sky;
    int pos_steer_turn, pos_steer_return;
    int sel_traffic, sel_max_police, sel_police_freq, sel_police_speed, sel_police_natural;
    int page = 0, sel = NF_APPLY_ALL, redraw = 1, first = 1, changed = 0, done = 0;
    int ready = 1, released = 1, k;
    unsigned held = 0;

    snprintf(path, sizeof path, "%s/%s", art_dir(),
             in_race ? "CHECK/CHKAUD.QFS" : "OPTION/AUDIO.QFS");
    if (!fsh_load(&g_art, path) || !fsh_palette(&g_art, 0, pal)) {
        fprintf(stderr, "renfs: %s is missing\n", path);
        return 0;
    }
    fe_build_clean_bg(g_clean_bg, &g_art, pal, in_race, 0);

    n_res = video_list_resolutions(res_list, MAX_RES);
    video_get_resolution(&cur_w, &cur_h, &cur_full);
    sel_extend = files_cfg_get("extend_screen", 0) ? 1 : 0;
    sel_full = cur_full ? 1 : 0;
    sel_car_dist = files_cfg_get("car_render_dist", 0) ? 1 : 0;
    sel_scene_dist = files_cfg_get("scene_dist", 0);
    if (sel_scene_dist < 0 || sel_scene_dist > 3)
        sel_scene_dist = 0;
    sel_other_phys = files_cfg_get("other_car_physics", 0) ? 1 : 0;
    sel_keep_dash = files_cfg_get("keep_dash", 0) ? 1 : 0;
    sel_all_mirror = files_cfg_get("mirror_all_cameras", 0) ? 1 : 0;
    sel_improved_sky = files_cfg_get("improved_sky", 0) ? 1 : 0;
    sel_full_mirror = (files_cfg_get("full_mirror", 0) || sel_keep_dash) ? 1 : 0;
    pos_steer_turn = steer_bar_pos(files_cfg_get("steer_turn_speed", 100));
    pos_steer_return = steer_bar_pos(files_cfg_get("steer_return_speed", 100));
    sel_traffic = files_cfg_get("traffic_density", 10);
    if (sel_traffic < 0)
        sel_traffic = 0;
    else if (sel_traffic > 100)
        sel_traffic = 100;
    sel_max_police = files_cfg_get("max_police", 1);
    if (sel_max_police < 1)
        sel_max_police = 1;
    else if (sel_max_police > 10)
        sel_max_police = 10;
    sel_police_freq = files_cfg_get("police_freq", 10);
    if (sel_police_freq < 0)
        sel_police_freq = 0;
    else if (sel_police_freq > 100)
        sel_police_freq = 100;
    sel_police_speed = files_cfg_get("police_speed", 100);
    if (sel_police_speed < 75)
        sel_police_speed = 75;
    else if (sel_police_speed > 200)
        sel_police_speed = 200;
    sel_police_natural = files_cfg_get("police_natural_stop", 0) ? 1 : 0;
    for (int i = 0; i < n_res; i++) {
        if (res_list[i].w == cur_w && res_list[i].h == cur_h) {
            sel_res = i;
            break;
        }
    }

    memset(black, 0, sizeof black);
    place(page, sel);
    if (g_mouse_active)
        fe_mouse_read();
    fe_mouse_save();

    while (!done) {
        int mx, my, over = -1;
        int prows = page_row_idx(page);

        mouse_read(&mx, &my);
        if (my > 425) {
            if (mx <= 0x141 && my <= 0x1e0)
                over = NF_DONE;
            else if (mx >= 0x143 && my <= 0x1df)
                over = NF_CANCEL;
        } else if (my >= PAGE_ROW_Y - 6) {
            over = prows;
        } else if (page == 0) {
            for (int i = 0; i < 10; i++) {
                if (my < p0_y[i] + 24) {
                    over = i;
                    break;
                }
            }
        } else {
            for (int i = 0; i < 9; i++) {
                if (my < p1_y[i] + 24) {
                    over = i;
                    break;
                }
            }
        }
        if (over >= 0 && over != sel) {
            sel = over;
            changed = 1;
        }

        if (redraw) {
            if (first) {
                video_palette(pal, 0, 256);
                inv_build();
                fe_styles_init();
                draw(page, sel, res_list, n_res, sel_res, sel_extend, sel_full,
                     sel_car_dist, sel_scene_dist, sel_other_phys, sel_full_mirror, sel_keep_dash,
                     sel_all_mirror, sel_improved_sky, pos_steer_turn, pos_steer_return, sel_traffic,
                     sel_max_police, sel_police_freq, sel_police_speed, sel_police_natural);
                video_palette(black, 0, 256);
                mouse_show(1);
                g_mouse_active = 1;
                fe_mouse_save();
                if (g_mouse_active)
                    fe_mouse_read();
                pal_fade_up(pal, 0, 256);
                fe_styles_init();
                first = 0;
            } else {
                draw(page, sel, res_list, n_res, sel_res, sel_extend, sel_full,
                     sel_car_dist, sel_scene_dist, sel_other_phys, sel_full_mirror, sel_keep_dash,
                     sel_all_mirror, sel_improved_sky, pos_steer_turn, pos_steer_return, sel_traffic,
                     sel_max_police, sel_police_freq, sel_police_speed, sel_police_natural);
                mouse_show(1);
                g_mouse_active = 1;
            }
            settimeout(12000);
            redraw = changed = 0;
        }
        if (changed) {
            fe_play_sound(0x47);
            redraw = 1;
            changed = 0;
        }

        if (!ready) {
            held += ticksince();
            if (held > 25)
                ready = 1;
        }
        if (g_mouse_active)
            fe_mouse_read();
        if (!g_mouse_buttons)
            released = 1;
        fe_mouse_moved();

        k = fe_read_keys();

        if (g_mouse_buttons == 1 && page == 1
            && (sel == NF_STEER_TURN || sel == NF_STEER_RETURN
                || sel == NF_TRAFFIC || sel == NF_MAX_POLICE
                || sel == NF_POLICE_FREQ || sel == NF_POLICE_SPEED)) {
            int changed_bar = 0;
            if (sel == NF_STEER_TURN)
                changed_bar = bar_click_pos(p1_y[NF_STEER_TURN], &pos_steer_turn);
            else if (sel == NF_STEER_RETURN)
                changed_bar = bar_click_pos(p1_y[NF_STEER_RETURN], &pos_steer_return);
            else if (sel == NF_TRAFFIC)
                changed_bar = bar_click_val(p1_y[NF_TRAFFIC], &sel_traffic);
            else if (sel == NF_MAX_POLICE)
                changed_bar = max_police_click(p1_y[NF_MAX_POLICE], &sel_max_police);
            else if (sel == NF_POLICE_FREQ)
                changed_bar = bar_click_val(p1_y[NF_POLICE_FREQ], &sel_police_freq);
            else if (sel == NF_POLICE_SPEED)
                changed_bar = police_speed_click(p1_y[NF_POLICE_SPEED], &sel_police_speed);
            if (changed_bar) {
                settimeout(12000);
                redraw = 1;
            }
        } else if (k == 0x20 || k == 0x0d || (g_mouse_buttons == 1 && released)) {
            fe_mouse_press();
            if (ready) {
                fe_play_sound(0x48);
                if (sel == NF_DONE) {
                    save_all(res_list, n_res, sel_res, sel_extend, sel_full,
                             sel_car_dist, sel_scene_dist, sel_other_phys,
                             sel_full_mirror, sel_keep_dash, sel_all_mirror,
                             sel_improved_sky, pos_steer_turn, pos_steer_return,
                             sel_traffic, sel_max_police, sel_police_freq,
                             sel_police_speed, sel_police_natural);
                    done = 1;
                } else if (sel == NF_CANCEL) {
                    done = 1;
                } else if (page == 0) {
                    switch (sel) {
                    case NF_RESOLUTION:
                        if (n_res > 0)
                            sel_res = (sel_res + 1) % n_res;
                        break;
                    case NF_EXTEND_SCREEN:
                        sel_extend ^= 1;
                        break;
                    case NF_DISPLAY_MODE:
                        sel_full ^= 1;
                        break;
                    case NF_CAR_DIST:
                        sel_car_dist ^= 1;
                        break;
                    case NF_SCENE_DIST:
                        sel_scene_dist = (sel_scene_dist + 1) % 4;
                        break;
                    case NF_FULL_MIRROR:
                        sel_full_mirror ^= 1;
                        if (!sel_full_mirror)
                            sel_keep_dash = 0;
                        break;
                    case NF_KEEP_DASH:
                        sel_keep_dash ^= 1;
                        if (sel_keep_dash)
                            sel_full_mirror = 1;
                        break;
                    case NF_ALL_MIRROR:
                        sel_all_mirror ^= 1;
                        break;
                    case NF_APPLY_ALL:
                        if (n_res > 0)
                            sel_res = n_res - 1;
                        sel_extend = 1;
                        sel_car_dist = 1;
                        sel_scene_dist = 3;
                        sel_full_mirror = 1;
                        sel_keep_dash = 1;
                        sel_all_mirror = 1;
                        sel_improved_sky = 1;
                        sel_other_phys = 1;
                        sel_police_natural = 1;
                        break;
                    case NF_CANCEL_ALL:
                        sel_res = 0;
                        sel_extend = 0;
                        sel_car_dist = 0;
                        sel_scene_dist = 0;
                        sel_full_mirror = 0;
                        sel_keep_dash = 0;
                        sel_all_mirror = 0;
                        sel_improved_sky = 0;
                        sel_other_phys = 0;
                        sel_police_natural = 0;
                        pos_steer_turn = STEER_BAR_DEFAULT_POS;
                        pos_steer_return = STEER_BAR_DEFAULT_POS;
                        sel_traffic = 10;
                        sel_max_police = 1;
                        sel_police_freq = 10;
                        sel_police_speed = 100;
                        break;
                    case NF_PAGE_0:
                        page = 1;
                        sel = NF_PAGE_1;
                        break;
                    }
                    if (!g_mouse_active)
                        place(page, sel);
                    redraw = 1;
                } else {
                    switch (sel) {
                    case NF_IMPROVED_SKY:
                        sel_improved_sky ^= 1;
                        if (!g_mouse_active)
                            place(page, sel);
                        redraw = 1;
                        break;
                    case NF_STEER_TURN:
                        if (bar_click_pos(p1_y[NF_STEER_TURN], &pos_steer_turn))
                            redraw = 1;
                        break;
                    case NF_STEER_RETURN:
                        if (bar_click_pos(p1_y[NF_STEER_RETURN], &pos_steer_return))
                            redraw = 1;
                        break;
                    case NF_OTHER_PHYSICS:
                        sel_other_phys ^= 1;
                        if (!g_mouse_active)
                            place(page, sel);
                        redraw = 1;
                        break;
                    case NF_TRAFFIC:
                        if (bar_click_val(p1_y[NF_TRAFFIC], &sel_traffic))
                            redraw = 1;
                        break;
                    case NF_MAX_POLICE:
                        if (max_police_click(p1_y[NF_MAX_POLICE], &sel_max_police))
                            redraw = 1;
                        break;
                    case NF_POLICE_FREQ:
                        if (bar_click_val(p1_y[NF_POLICE_FREQ], &sel_police_freq))
                            redraw = 1;
                        break;
                    case NF_POLICE_SPEED:
                        if (police_speed_click(p1_y[NF_POLICE_SPEED], &sel_police_speed))
                            redraw = 1;
                        break;
                    case NF_POLICE_NATURAL:
                        sel_police_natural ^= 1;
                        if (!g_mouse_active)
                            place(page, sel);
                        redraw = 1;
                        break;
                    case NF_PAGE_1:
                        page = 0;
                        sel = NF_PAGE_0;
                        if (!g_mouse_active)
                            place(page, sel);
                        redraw = 1;
                        break;
                    }
                }
            }
            released = ready = 0;
            held = 0;
            ticksince();
        } else if (k && ready) {
            int keep_ready = 0;
            if (k == 0x1b) {
                fe_play_sound(0x48);
                done = 1;
            } else if (k == 0x4800) {
                fe_mouse_hide();
                if (sel >= NF_DONE)
                    sel = prows;
                else if (sel <= 0)
                    sel = NF_DONE;
                else
                    sel--;
                changed = 1;
                place(page, sel);
            } else if (k == 0x5000) {
                fe_mouse_hide();
                if (sel >= NF_DONE)
                    sel = 0;
                else if (sel >= prows)
                    sel = NF_DONE;
                else
                    sel++;
                changed = 1;
                place(page, sel);
            } else if (k == 0x4b00 || k == 0x4d00) {
                fe_mouse_hide();
                if (sel >= NF_DONE) {
                    sel = sel == NF_DONE ? NF_CANCEL : NF_DONE;
                    changed = 1;
                    place(page, sel);
                } else if (sel == prows) {
                    fe_play_sound(0x48);
                    page ^= 1;
                    sel = page_row_idx(page);
                    redraw = 1;
                    place(page, sel);
                } else if (page == 0) {
                    if (sel != NF_APPLY_ALL && sel != NF_CANCEL_ALL) {
                        fe_play_sound(0x48);
                        switch (sel) {
                        case NF_RESOLUTION:
                            if (n_res > 0)
                                sel_res = (sel_res + (k == 0x4d00 ? 1 : n_res - 1)) % n_res;
                            break;
                        case NF_EXTEND_SCREEN:
                            sel_extend ^= 1;
                            break;
                        case NF_DISPLAY_MODE:
                            sel_full ^= 1;
                            break;
                        case NF_CAR_DIST:
                            sel_car_dist ^= 1;
                            break;
                        case NF_SCENE_DIST:
                            sel_scene_dist = (sel_scene_dist + (k == 0x4d00 ? 1 : 3)) % 4;
                            break;
                        case NF_FULL_MIRROR:
                            sel_full_mirror ^= 1;
                            if (!sel_full_mirror)
                                sel_keep_dash = 0;
                            break;
                        case NF_KEEP_DASH:
                            sel_keep_dash ^= 1;
                            if (sel_keep_dash)
                                sel_full_mirror = 1;
                            break;
                        case NF_ALL_MIRROR:
                            sel_all_mirror ^= 1;
                            break;
                        }
                        redraw = 1;
                        place(page, sel);
                    }
                } else if (sel == NF_IMPROVED_SKY) {
                    fe_play_sound(0x48);
                    sel_improved_sky ^= 1;
                    redraw = 1;
                    place(page, sel);
                } else if (sel == NF_STEER_TURN || sel == NF_STEER_RETURN) {
                    int step = (k == 0x4b00) ? -1 : 1;
                    int *p = sel == NF_STEER_TURN ? &pos_steer_turn : &pos_steer_return;
                    if ((step < 0 && *p > 0) || (step > 0 && *p < STEER_BAR_MAX))
                        *p += step;
                    redraw = 1;
                    place(page, sel);
                    keep_ready = 1;
                } else if (sel == NF_OTHER_PHYSICS) {
                    fe_play_sound(0x48);
                    sel_other_phys ^= 1;
                    redraw = 1;
                    place(page, sel);
                } else if (sel == NF_TRAFFIC || sel == NF_POLICE_FREQ) {
                    int step = k == 0x4d00 ? 5 : -5;
                    int *tv = sel == NF_TRAFFIC ? &sel_traffic : &sel_police_freq;
                    int nv = *tv + step;
                    if (nv < 0)
                        nv = 0;
                    else if (nv > 100)
                        nv = 100;
                    if (nv != *tv) {
                        fe_play_sound(0x48);
                        *tv = nv;
                        redraw = 1;
                    }
                    place(page, sel);
                } else if (sel == NF_MAX_POLICE) {
                    int step = k == 0x4d00 ? 1 : -1;
                    int nv = sel_max_police + step;
                    if (nv < 1)
                        nv = 1;
                    else if (nv > 10)
                        nv = 10;
                    if (nv != sel_max_police) {
                        fe_play_sound(0x48);
                        sel_max_police = nv;
                        redraw = 1;
                    }
                    place(page, sel);
                } else if (sel == NF_POLICE_SPEED) {
                    int step = k == 0x4d00 ? 5 : -5;
                    int nv = sel_police_speed + step;
                    if (nv < 75)
                        nv = 75;
                    else if (nv > 200)
                        nv = 200;
                    if (nv != sel_police_speed) {
                        fe_play_sound(0x48);
                        sel_police_speed = nv;
                        redraw = 1;
                    }
                    place(page, sel);
                } else if (sel == NF_POLICE_NATURAL) {
                    fe_play_sound(0x48);
                    sel_police_natural ^= 1;
                    redraw = 1;
                    place(page, sel);
                }
            }
            if (!keep_ready)
                ready = 0;
            held = 0;
            ticksince();
        } else if (!k)
            ready = 1;

        video_retrace();
        if (g_quit)
            done = 1;
        if (!done && !first && (timedout() || (g_mouse_buttons == 2 && released))) {
            fe_play_sound(0x48);
            save_all(res_list, n_res, sel_res, sel_extend, sel_full,
                     sel_car_dist, sel_scene_dist, sel_other_phys,
                     sel_full_mirror, sel_keep_dash, sel_all_mirror,
                     sel_improved_sky, pos_steer_turn, pos_steer_return,
                     sel_traffic, sel_max_police, sel_police_freq,
                     sel_police_speed, sel_police_natural);
            done = 1;
        }
    }

    pal_fade_down(0, 256);
    fsh_free(&g_art);
    settimeout(12000);
    fe_mouse_save();
    return 0;
}

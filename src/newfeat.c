/* The port's own "New Features" submenu, styled as a full Options sub-screen like
   Audio / Graphics Detail. New items added later just extend the enum, row positions,
   draw() and step handler below. */
#include "newfeat.h"
#include "fe.h"
#include "files.h"
#include "font.h"
#include "fsh.h"
#include "menu.h"
#include "sound.h"
#include "video.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { NF_RESOLUTION, NF_EXTEND_SCREEN, NF_DISPLAY_MODE, NF_CAR_DIST, NF_SCENE_DIST, NF_OTHER_PHYSICS, NF_FULL_MIRROR, NF_KEEP_DASH, NF_DONE, NF_CANCEL };

#define MAX_RES 64

/* row y positions (8 rows, evenly spaced above Done/Cancel) and mouse placement */
static const int row_text_y[8] = { 100, 140, 180, 220, 260, 300, 340, 380 };
static const int row_x[10] = { 240, 240, 240, 240, 240, 240, 240, 240, 40, 565 };
static const int row_y[10] = { 111, 151, 191, 231, 271, 311, 351, 391, 450, 450 };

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

static void draw_row(int sel, int row, const char *label, const char *val)
{
    int y = row_text_y[row];
    fe_style(sel == row ? 1 : 0);
    fe_text(label, 6, y);
    fe_text(val, 520 - text_width(&g_fe_font, val), y);
}

static void draw(int sel, const video_res *res_list, int n_res, int sel_res, int sel_extend,
                 int sel_full, int sel_car_dist, int sel_scene_dist,
                 int sel_other_phys, int sel_full_mirror, int sel_keep_dash)
{
    static const char *const scene_labels[4] = { "Off", "2x", "3x", "4x" };
    char val[64];

    for (int y = 0; y < 480 && y < g_fb_h; y++)
        memcpy(g_fb + y * g_fb_w, g_clean_bg + y * 640, 640);

    draw_title("New features", 5, 63);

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
    draw_row(sel, NF_RESOLUTION, "Screen resolution", val);
    draw_row(sel, NF_EXTEND_SCREEN, "Extend screen", sel_extend ? "On" : "Off");
    draw_row(sel, NF_DISPLAY_MODE, "Display mode", sel_full ? "Fullscreen" : "Windowed");
    draw_row(sel, NF_CAR_DIST, "Increase car render distance", sel_car_dist ? "On" : "Off");
    draw_row(sel, NF_SCENE_DIST, "Increase scene distance", scene_labels[sel_scene_dist & 3]);
    draw_row(sel, NF_OTHER_PHYSICS, "Improved other car physics", sel_other_phys ? "On" : "Off");
    draw_row(sel, NF_FULL_MIRROR, "Render full mirror view", sel_full_mirror ? "On" : "Off");
    draw_row(sel, NF_KEEP_DASH, "Keep dashboard view", sel_keep_dash ? "On" : "Off");

    if (sel == NF_DONE)
        art("donl");
    if (sel == NF_CANCEL)
        art("canl");
}

static void place(int sel)
{
    mouse_place(row_x[sel], row_y[sel]);
    fe_mouse_save();
}

int fe_new_features(int in_race)
{
    unsigned char pal[768], black[768];
    char path[256];
    video_res res_list[MAX_RES];
    int n_res, cur_w, cur_h, cur_full;
    int sel_res = 0, sel_extend, sel_full, sel_car_dist, sel_scene_dist, sel_other_phys;
    int sel_full_mirror, sel_keep_dash;
    int sel = NF_RESOLUTION, redraw = 1, first = 1, changed = 0, done = 0;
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
    sel_full_mirror = (files_cfg_get("full_mirror", 0) || sel_keep_dash) ? 1 : 0;
    for (int i = 0; i < n_res; i++) {
        if (res_list[i].w == cur_w && res_list[i].h == cur_h) {
            sel_res = i;
            break;
        }
    }

    memset(black, 0, sizeof black);
    place(sel);
    if (g_mouse_active)
        fe_mouse_read();
    fe_mouse_save();

    while (!done) {
        int mx, my, over = -1;

        mouse_read(&mx, &my);
        if (my <= 131)
            over = NF_RESOLUTION;
        else if (my <= 171)
            over = NF_EXTEND_SCREEN;
        else if (my <= 211)
            over = NF_DISPLAY_MODE;
        else if (my <= 251)
            over = NF_CAR_DIST;
        else if (my <= 291)
            over = NF_SCENE_DIST;
        else if (my <= 331)
            over = NF_OTHER_PHYSICS;
        else if (my <= 371)
            over = NF_FULL_MIRROR;
        else if (my <= 420)
            over = NF_KEEP_DASH;
        else if (mx <= 0x141 && my <= 0x1e0)
            over = NF_DONE;
        else if (mx >= 0x143 && my <= 0x1df)
            over = NF_CANCEL;
        if (over >= 0 && over != sel) {
            sel = over;
            changed = 1;
        }

        if (redraw) {
            if (first) {
                video_palette(pal, 0, 256);
                inv_build();
                fe_styles_init();
                draw(sel, res_list, n_res, sel_res, sel_extend, sel_full,
                     sel_car_dist, sel_scene_dist, sel_other_phys, sel_full_mirror, sel_keep_dash);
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
                draw(sel, res_list, n_res, sel_res, sel_extend, sel_full,
                     sel_car_dist, sel_scene_dist, sel_other_phys, sel_full_mirror, sel_keep_dash);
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

        if (k == 0x20 || k == 0x0d || (g_mouse_buttons == 1 && released)) {
            fe_mouse_press();
            if (ready) {
                fe_play_sound(0x48);
                switch (sel) {
                case NF_RESOLUTION:
                    if (n_res > 0)
                        sel_res = (sel_res + 1) % n_res;
                    if (!g_mouse_active)
                        place(sel);
                    redraw = 1;
                    break;
                case NF_EXTEND_SCREEN:
                    sel_extend ^= 1;
                    if (!g_mouse_active)
                        place(sel);
                    redraw = 1;
                    break;
                case NF_DISPLAY_MODE:
                    sel_full ^= 1;
                    if (!g_mouse_active)
                        place(sel);
                    redraw = 1;
                    break;
                case NF_CAR_DIST:
                    sel_car_dist ^= 1;
                    if (!g_mouse_active)
                        place(sel);
                    redraw = 1;
                    break;
                case NF_SCENE_DIST:
                    sel_scene_dist = (sel_scene_dist + 1) % 4;
                    if (!g_mouse_active)
                        place(sel);
                    redraw = 1;
                    break;
                case NF_OTHER_PHYSICS:
                    sel_other_phys ^= 1;
                    if (!g_mouse_active)
                        place(sel);
                    redraw = 1;
                    break;
                case NF_FULL_MIRROR:
                    sel_full_mirror ^= 1;
                    if (!sel_full_mirror)
                        sel_keep_dash = 0;
                    if (!g_mouse_active)
                        place(sel);
                    redraw = 1;
                    break;
                case NF_KEEP_DASH:
                    sel_keep_dash ^= 1;
                    if (sel_keep_dash)
                        sel_full_mirror = 1;
                    if (!g_mouse_active)
                        place(sel);
                    redraw = 1;
                    break;
                case NF_DONE:
                    if (n_res > 0)
                        video_set_resolution(res_list[sel_res].w, res_list[sel_res].h, sel_full);
                    files_cfg_set("extend_screen", sel_extend);
                    files_cfg_set("car_render_dist", sel_car_dist);
                    files_cfg_set("scene_dist", sel_scene_dist);
                    files_cfg_set("other_car_physics", sel_other_phys);
                    files_cfg_set("full_mirror", sel_full_mirror);
                    files_cfg_set("keep_dash", sel_keep_dash);
                    done = 1;
                    break;
                case NF_CANCEL:
                    done = 1;
                    break;
                }
            }
            released = ready = 0;
            held = 0;
            ticksince();
        } else if (k && ready) {
            if (k == 0x1b) {
                fe_play_sound(0x48);
                done = 1;
            } else if (k == 0x4800) {
                fe_mouse_hide();
                sel = (sel == NF_CANCEL ? NF_DONE : sel) - 1;
                if (sel < 0)
                    sel = NF_DONE;
                changed = 1;
                place(sel);
            } else if (k == 0x5000) {
                fe_mouse_hide();
                sel = sel >= NF_DONE ? NF_RESOLUTION : sel + 1;
                changed = 1;
                place(sel);
            } else if (k == 0x4b00 || k == 0x4d00) {
                fe_mouse_hide();
                if (sel == NF_RESOLUTION) {
                    if (n_res > 0) {
                        fe_play_sound(0x48);
                        sel_res = (sel_res + (k == 0x4d00 ? 1 : n_res - 1)) % n_res;
                        redraw = 1;
                        place(sel);
                    }
                } else if (sel == NF_EXTEND_SCREEN) {
                    fe_play_sound(0x48);
                    sel_extend ^= 1;
                    redraw = 1;
                    place(sel);
                } else if (sel == NF_DISPLAY_MODE) {
                    fe_play_sound(0x48);
                    sel_full ^= 1;
                    redraw = 1;
                    place(sel);
                } else if (sel == NF_CAR_DIST) {
                    fe_play_sound(0x48);
                    sel_car_dist ^= 1;
                    redraw = 1;
                    place(sel);
                } else if (sel == NF_SCENE_DIST) {
                    fe_play_sound(0x48);
                    sel_scene_dist = (sel_scene_dist + (k == 0x4d00 ? 1 : 3)) % 4;
                    redraw = 1;
                    place(sel);
                } else if (sel == NF_OTHER_PHYSICS) {
                    fe_play_sound(0x48);
                    sel_other_phys ^= 1;
                    redraw = 1;
                    place(sel);
                } else if (sel == NF_FULL_MIRROR) {
                    fe_play_sound(0x48);
                    sel_full_mirror ^= 1;
                    if (!sel_full_mirror)
                        sel_keep_dash = 0;
                    redraw = 1;
                    place(sel);
                } else if (sel == NF_KEEP_DASH) {
                    fe_play_sound(0x48);
                    sel_keep_dash ^= 1;
                    if (sel_keep_dash)
                        sel_full_mirror = 1;
                    redraw = 1;
                    place(sel);
                } else if (sel >= NF_DONE) {
                    sel = sel == NF_DONE ? NF_CANCEL : NF_DONE;
                    changed = 1;
                    place(sel);
                }
            }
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
            if (n_res > 0)
                video_set_resolution(res_list[sel_res].w, res_list[sel_res].h, sel_full);
            files_cfg_set("extend_screen", sel_extend);
            files_cfg_set("car_render_dist", sel_car_dist);
            files_cfg_set("scene_dist", sel_scene_dist);
            files_cfg_set("other_car_physics", sel_other_phys);
            files_cfg_set("full_mirror", sel_full_mirror);
            files_cfg_set("keep_dash", sel_keep_dash);
            done = 1;
        }
    }

    pal_fade_down(0, 256);
    fsh_free(&g_art);
    settimeout(12000);
    fe_mouse_save();
    return 0;
}

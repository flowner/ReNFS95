/* The dashboard (load_dash 0x2e8d4; NOTES §4.7, §4.11). */
#include "dash.h"
#include "racepal.h"
#include "exe.h"
#include "files.h"
#include "trackfam.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

dash_state g_dash;

static int s16(const unsigned char *p)
{
    return (short)(p[0] | p[1] << 8);
}

static int i32(const unsigned char *p)
{
    return (int)((unsigned)p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24);
}

static const unsigned char *named(const char *name)
{
    shape s;

    if (!fsh_find(&g_dash.file, name, &s)) {
        fprintf(stderr, "renfs: the dashboard has no picture %.4s\n", name);
        return 0;
    }
    return s.head;
}

/* a picture by the name in one of the program's tables of names */
static const unsigned char *table_named(unsigned table, int i)
{
    return named((const char *)exe_at((unsigned)exe_i32(table + 4 * i), 4));
}

/* a picture's attachment block (type 0x7c) along its chain of blocks */
static const unsigned char *attachment(const unsigned char *head)
{
    unsigned next;

    while (head[0] != 0x7c) {
        next = head[1] | head[2] << 8 | head[3] << 16;
        if (!next)
            return 0;
        head += next;
    }
    return head;
}

/* a picture's points (its attachment block's from +8, x and y), each on the screen from
   the picture's centre and the corner given: n of them, or (n < 0) as many as the block
   says (+4), up to -n */
static int points(const unsigned char *pic, int x, int y, int (*pt)[2], int n)
{
    const unsigned char *b = attachment(pic);
    int i;

    if (!b)
        return 0;
    if (n < 0)
        n = b[4] < -n ? b[4] : -n;
    for (i = 0; i < n; i++) {
        pt[i][0] = s16(pic + 8) + i32(b + 8 + 8 * i) + x;
        pt[i][1] = s16(pic + 10) + i32(b + 12 + 8 * i) + y;
    }
    return n;
}

/* the pictures and places the race's dashboard draws with */
static int dash_places(const char *car, int number, int hires)
{
    char path[64];
    long len;
    int i, k;

    g_dash.dash = named("dash");
    g_dash.tach = named("tach");
    g_dash.sped = named("sped");
    if (!g_dash.dash || !g_dash.tach || !g_dash.sped)
        return 0;
    if (!hires)
        for (i = 0; i < 7; i++)
            for (k = 0; k < 2; k++) {
                g_dash.wheel[k][i] = table_named(k ? 0xf9c70 : 0xf9c54, i);     /* SE: 0xea8d4, 0xea8b8 */
                g_dash.over_tach[k][i] = table_named(k ? 0xf9cc4 : 0xf9c8c, i); /* SE: 0xea928, 0xea8f0 */
                g_dash.over_sped[k][i] = table_named(k ? 0xf9ce0 : 0xf9ca8, i); /* SE: 0xea944, 0xea90c */
                if (!g_dash.wheel[k][i] || !g_dash.over_tach[k][i] || !g_dash.over_sped[k][i])
                    return 0;
            }
    else {
        /* at 640x480 six each way (SE: 0xea828 ..) */
        int last[2] = { 0, 0 };

        for (i = 0; i < 6; i++)
            for (k = 0; k < 2; k++) {
                shape s;
                const char *n = (const char *)exe_at((unsigned)exe_i32((k ? 0xf9bdc : 0xf9bc4) + 4 * i), 4);

                if (fsh_find(&g_dash.file, n, &s))
                    last[k] = i;
                g_dash.wheel[k][i] = table_named(k ? 0xf9bdc : 0xf9bc4, last[k]);
                if (!g_dash.wheel[k][i])
                    return 0;
                n = (const char *)exe_at((unsigned)exe_i32((k ? 0xf9c24 : 0xf9bf4) + 4 * i), 4);
                g_dash.over_tach[k][i] = fsh_find(&g_dash.file, n, &s) ? s.head
                    : table_named(k ? 0xf9c24 : 0xf9bf4, last[k]);
                n = (const char *)exe_at((unsigned)exe_i32((k ? 0xf9c3c : 0xf9c0c) + 4 * i), 4);
                g_dash.over_sped[k][i] = fsh_find(&g_dash.file, n, &s) ? s.head
                    : table_named(k ? 0xf9c3c : 0xf9c0c, last[k]);
            }
    }
    /* the gear lever's pictures (0x2ed90) */
    g_dash.gate = named("gate");
    g_dash.gate_back = named("gbak");
    if (!g_dash.gate || !g_dash.gate_back)
        return 0;
    for (i = 0; i < 4; i++) {
        shape s;

        g_dash.knob_n = i + 1;
        if (!fsh_find(&g_dash.file, (const char *)exe_at((unsigned)exe_i32(0xf9d28 + 4 * i), 4), &s)) /* SE: 0xea98c */
            break;
        g_dash.knob[i] = s.head;
    }
    if (!g_dash.knob[0])
        return 0;

    g_dash.digital = number == 3 || number == 0xb;
    if (g_dash.digital)
        for (i = 0; i < 11; i++)
            if (!(g_dash.digit[i] = table_named(0xf9cfc, i))) /* SE: 0xea960 */
                return 0;

    /* the gauges' boxes: their pictures' places and sizes */
    g_dash.tach_box[0] = s16(g_dash.tach + 0xc);
    g_dash.tach_box[1] = s16(g_dash.tach + 0xe);
    g_dash.tach_box[2] = s16(g_dash.tach + 4);
    g_dash.tach_box[3] = s16(g_dash.tach + 6);
    g_dash.sped_box[0] = s16(g_dash.sped + 0xc);
    g_dash.sped_box[1] = s16(g_dash.sped + 0xe);
    g_dash.sped_box[2] = s16(g_dash.sped + 4);
    g_dash.sped_box[3] = s16(g_dash.sped + 6);

    /* the dashboard's ten places: 8 and 9 kept from 2 and 3 */
    if (points(g_dash.dash, s16(g_dash.dash + 0xc), s16(g_dash.dash + 0xe), g_dash.place, 10) < 10)
        return 0;
    for (i = 0; i < 2; i++)
        for (k = 0; k < 2; k++)
            g_dash.place[8 + i][k] -= g_dash.place[2 + i][k];

    /* the needles' points, round each gauge from its box's corner */
    g_dash.tach_n = points(g_dash.tach, g_dash.tach_box[0], g_dash.tach_box[1], g_dash.tach_pt, -30);
    g_dash.sped_n = points(g_dash.sped, g_dash.sped_box[0], g_dash.sped_box[1], g_dash.sped_pt, -30);
    /* the gate's nine points, from its corner (0x2f123) */
    if (points(g_dash.gate, s16(g_dash.gate + 0xc), s16(g_dash.gate + 0xe), g_dash.gate_pt, 9) < 9)
        return 0;
    /* the speedometer's point 12 half way between 11 and 13 */
    for (k = 0; k < 2; k++)
            g_dash.sped_pt[12][k] = (g_dash.sped_pt[11][k] + g_dash.sped_pt[13][k]) / 2;

    snprintf(path, sizeof path, "SIMDATA/DASH/%s%s.FMM", car, hires ? "DH" : "DL");
    g_dash.fmm = file_load(path, &len);
    if (ww_count(g_dash.fmm) < 4) {
        fprintf(stderr, "renfs: %s is missing\n", path);
        return 0;
    }
    for (i = 0; i < 4; i++)
        g_dash.list[i] = ww_entry(g_dash.fmm, i);
    return 1;
}

static unsigned u16(const unsigned char *p)
{
    return (unsigned)(p[0] | p[1] << 8);
}

static void load_wide_dash(dash_wide *out, const char *car, const char *aspect)
{
    char path[96], car_up[32];
    unsigned char *raw;
    long len = 0;
    int w, h, pad_l, pad_r, max_win_y, mirror_ext_w, i;
    long sz_l, sz_r;

    for (i = 0; car[i] && i < (int)sizeof car_up - 1; i++)
        car_up[i] = (car[i] >= 'a' && car[i] <= 'z') ? (char)(car[i] - 32) : car[i];
    car_up[i] = 0;

    snprintf(path, sizeof path, "SIMDATA/DASH/%s_%s.wdsh", car_up, aspect);
    raw = file_load_asset(path, &len);
    if (!raw) {
        snprintf(path, sizeof path, "assets/dash/%s_%s.wdsh", car_up, aspect);
        raw = file_load_asset(path, &len);
    }
    if (!raw)
        return;
    if (len < 16 || memcmp(raw, "WDSH", 4) != 0) {
        free(raw);
        return;
    }
    w = (int)u16(raw + 4);
    h = (int)u16(raw + 6);
    pad_l = (int)u16(raw + 8);
    pad_r = (int)u16(raw + 10);
    max_win_y = (int)u16(raw + 12);
    mirror_ext_w = (int)u16(raw + 14);
    if (mirror_ext_w < 0)
        mirror_ext_w = 0;
    if (mirror_ext_w > pad_r)
        mirror_ext_w = pad_r;
    sz_l = (long)pad_l * h;
    sz_r = (long)pad_r * h;
    if (h != 480 || pad_l <= 0 || pad_r <= 0 || pad_l + 640 + pad_r != w
        || len < 16 + sz_l + sz_r) {
        free(raw);
        return;
    }
    out->left = malloc((size_t)sz_l);
    out->right = malloc((size_t)sz_r);
    if (!out->left || !out->right) {
        free(out->left);
        free(out->right);
        out->left = out->right = 0;
        free(raw);
        return;
    }
    memcpy(out->left, raw + 16, (size_t)sz_l);
    memcpy(out->right, raw + 16 + sz_l, (size_t)sz_r);
    out->w = w;
    out->h = h;
    out->pad_l = pad_l;
    out->pad_r = pad_r;
    out->max_win_y = max_win_y > 0 && max_win_y <= 480 ? max_win_y : 480;
    out->mirror_ext_w = mirror_ext_w;
    free(raw);
}

int dash_load(const char *car, int number, int hires)
{
    char path[64];
    shape s;
    unsigned char *head;
    int i;

    dash_free();
    snprintf(path, sizeof path, "SIMDATA/DASH/%s%s.FSH", car, hires ? "DH" : "DL");
    if (!fsh_load(&g_dash.file, path)) {
        fprintf(stderr, "renfs: %s is missing\n", path);
        return 0;
    }
    /* "!pal", 8-bit ones made 6-bit; else the palette block after "dash" */
    if (fsh_find(&g_dash.file, "!pal", &s)) {
        head = (unsigned char *)s.head;
        g_dash.pal = head + 0x10;
        if (head[0] == 0x24)
            for (i = 0; i < 0x300; i++)
                g_dash.pal[i] >>= 2;
    } else if (fsh_find(&g_dash.file, "dash", &s)) {
        head = (unsigned char *)s.head;
        g_dash.pal = head + (int)((unsigned)(head[1] | head[2] << 8 | head[3] << 16)) + 0x10;
    } else {
        fprintf(stderr, "renfs: %s has no palette\n", path);
        dash_free();
        return 0;
    }
    if (!dash_places(car, number, hires)) {
        dash_free();
        return 0;
    }
    if (hires) {
        load_wide_dash(&g_dash.wide_16x10, car, "16x10");
        load_wide_dash(&g_dash.wide_16x9, car, "16x9");
    }
    return 1;
}

void dash_free(void)
{
    fsh_free(&g_dash.file);
    free(g_dash.fmm);
    free(g_dash.wide_16x10.left);
    free(g_dash.wide_16x10.right);
    free(g_dash.wide_16x9.left);
    free(g_dash.wide_16x9.right);
    memset(&g_dash, 0, sizeof g_dash);
}

void dash_queue_colours(void)
{
    pal_queue_piece(0, 0x30, g_dash.pal);
}

static void remap_wide(dash_wide *wd)
{
    if (!wd->left || !wd->right || !g_dash.pal)
        return;
    pal_remap_pixels(wd->left, (long)wd->pad_l * wd->h, g_dash.pal);
    pal_remap_pixels(wd->right, (long)wd->pad_r * wd->h, g_dash.pal);
}

void dash_remap_wide(void)
{
    remap_wide(&g_dash.wide_16x10);
    remap_wide(&g_dash.wide_16x9);
}

void cockpit_queue_colours(void)
{
    /* 1995 TNFS.EXE (0x872d3) queues 10 colours at 0xf0 from the loaded mask palette */
    static const unsigned char dflt[39] = {
        0,0,0, 12,12,12, 24,24,24, 38,38,38, 52,52,52, 63,63,63,
        63,56,0, 63,36,0, 60,0,0, 0,48,0, 0,24,58, 28,28,36, 48,48,48
    };
    pal_queue_piece(0xf0, 13, dflt);
}

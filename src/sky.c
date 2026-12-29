/* The sky behind the road (NOTES §4.7). */
#include "sky.h"
#include "exe.h"
#include "config.h"
#include "files.h"
#include "font.h"
#include "racepal.h"
#include "track.h"
#include "trackfam.h"
#include "trackinfo.h"
#include "view.h"
#include "polyfill.h"
#include "raster.h"
#include "roaddraw.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SKY_STEPS_MAX (1280 * RS_MAX + 16)
int g_sky_steps[SKY_STEPS_MAX];   /* 0x12df40: a column's x in the picture, from the middle */
static int g_sky_steps_fp[SKY_STEPS_MAX]; /* 16.16 original-texture column offsets */
unsigned char g_sky_rows[480 * RS_MAX];  /* 0x12dd60: a screen row's row of the picture */
static int g_columns;          /* 0x12efb8 */
static int g_squash;           /* 0x12efbc */

typedef struct {
    int w, h, cx, cy;
    int orig_w, orig_h;
    unsigned char pal[768];      /* 6-bit RGB from .hsky, tinted via pal_tint */
    unsigned char *raw_pixels;   /* decoded .hsky indices (0..253) */
    unsigned char *pixels;       /* remapped to current race palette */
    int remapped;
} improved_sky;

static improved_sky g_isky;
static int g_improved_sky;

static int rd16(const unsigned char *p)
{
    return (short)(p[0] | p[1] << 8);
}

static int u16(const unsigned char *p)
{
    return (int)(p[0] | p[1] << 8);
}

static int use_improved_sky(void)
{
    return g_improved_sky && g_isky.pixels && g_isky.remapped;
}

void sky_free_improved(void)
{
    free(g_isky.raw_pixels);
    free(g_isky.pixels);
    memset(&g_isky, 0, sizeof g_isky);
}

void sky_set_improved(int on)
{
    g_improved_sky = on ? 1 : 0;
}

static int packbits_decode(const unsigned char *src, long src_len,
                           unsigned char *dst, long dst_len)
{
    long sp = 0, dp = 0;

    while (sp < src_len && dp < dst_len) {
        unsigned char b = src[sp++];
        if (b < 128) {
            long cnt = (long)b + 1;
            if (sp + cnt > src_len || dp + cnt > dst_len)
                return 0;
            memcpy(dst + dp, src + sp, (size_t)cnt);
            sp += cnt;
            dp += cnt;
        } else if (b > 128) {
            long cnt = 257L - (long)b;
            if (sp >= src_len || dp + cnt > dst_len)
                return 0;
            memset(dst + dp, src[sp++], (size_t)cnt);
            dp += cnt;
        }
    }
    return dp == dst_len;
}

void sky_load_improved(const char *track_name)
{
    char path[96], up[16];
    unsigned char *raw;
    long len = 0, npix;
    int w, h, cx, cy, ow, oh, i;

    sky_free_improved();
    if (!track_name || !track_name[0])
        return;
    for (i = 0; track_name[i] && i < (int)sizeof up - 1; i++) {
        char c = track_name[i];
        up[i] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
    }
    up[i] = 0;

    snprintf(path, sizeof path, "SIMDATA/SKY/%s.hsky", up);
    raw = file_load_asset(path, &len);
    if (!raw) {
        snprintf(path, sizeof path, "assets/sky/%s.hsky", up);
        raw = file_load_asset(path, &len);
    }
    if (!raw)
        return;
    if (len < 16 + 768 || memcmp(raw, "HSKY", 4) != 0) {
        free(raw);
        return;
    }
    w = u16(raw + 4);
    h = u16(raw + 6);
    cx = rd16(raw + 8);
    cy = rd16(raw + 10);
    ow = u16(raw + 12);
    oh = u16(raw + 14);
    if (w <= 0 || h <= 0 || ow <= 0 || oh <= 0 || w > 8192 || h > 4096) {
        free(raw);
        return;
    }
    npix = (long)w * h;
    g_isky.raw_pixels = malloc((size_t)npix);
    g_isky.pixels = malloc((size_t)npix);
    if (!g_isky.raw_pixels || !g_isky.pixels) {
        sky_free_improved();
        free(raw);
        return;
    }
    if (!packbits_decode(raw + 16 + 768, len - (16 + 768), g_isky.raw_pixels, npix)) {
        sky_free_improved();
        free(raw);
        return;
    }
    memcpy(g_isky.pal, raw + 16, 768);
    pal_tint(0, 0x100, g_isky.pal);
    g_isky.w = w;
    g_isky.h = h;
    g_isky.cx = cx;
    g_isky.cy = cy;
    g_isky.orig_w = ow;
    g_isky.orig_h = oh;
    g_isky.remapped = 0;
    free(raw);
}

void sky_remap_improved(void)
{
    static const signed char bayer4[4][4] = {
        { -8,  0, -6,  2 },
        {  4, -4,  6, -2 },
        { -5,  3, -7,  1 },
        {  7, -1,  5, -3 }
    };
    unsigned char base_rgb[256][3];
    unsigned char plain_map[256];
    int i, x, y, w = g_isky.w, h = g_isky.h;

    if (!g_isky.raw_pixels || !g_isky.pixels)
        return;
    for (i = 0; i < 256; i++) {
        int r = (g_isky.pal[3 * i + 0] * 255 + 32) / 63;
        int g = (g_isky.pal[3 * i + 1] * 255 + 32) / 63;
        int b = (g_isky.pal[3 * i + 2] * 255 + 32) / 63;
        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (b > 255) b = 255;
        base_rgb[i][0] = (unsigned char)r;
        base_rgb[i][1] = (unsigned char)g;
        base_rgb[i][2] = (unsigned char)b;
        plain_map[i] = (unsigned char)nearest_colour(
            ((unsigned long)r << 16) | ((unsigned long)g << 8) | (unsigned long)b);
    }

    for (y = 0; y < h; y++) {
        const unsigned char *src = g_isky.raw_pixels + (long)y * w;
        unsigned char *dst = g_isky.pixels + (long)y * w;
        if (y == 0 || y == h - 1) {
            for (x = 0; x < w; x++)
                dst[x] = plain_map[src[x]];
        } else {
            const signed char *brow = bayer4[y & 3];
            for (x = 0; x < w; x++) {
                unsigned char idx = src[x];
                int d = brow[x & 3];
                int r = (int)base_rgb[idx][0] + d;
                int g = (int)base_rgb[idx][1] + d;
                int b = (int)base_rgb[idx][2] + d;
                if (r < 0) r = 0; else if (r > 255) r = 255;
                if (g < 0) g = 0; else if (g > 255) g = 255;
                if (b < 0) b = 0; else if (b > 255) b = 255;
                dst[x] = (unsigned char)nearest_colour(
                    ((unsigned long)r << 16) | ((unsigned long)g << 8) | (unsigned long)b);
            }
        }
    }
    g_isky.remapped = 1;
}

/* a / b in 16.16, the whole part and the remainder divided apart (EA's way) */
static int fixdiv(int a, int b)
{
    int q = a / b, r = a % b;
    return (int)((unsigned)q << 16) + (int)((long long)r * 65536 / b);
}

/* a × b in 16.16, rounded by the bit below */
static int fixmul(int a, int b)
{
    long long p = (long long)a * b;
    return (int)(p >> 16) + (int)(p >> 15 & 1);
}

void sky_tables_wide(int width, int ref_width, int half_fov, int scale, int squash)
{
    int half = width / 2, ref_half = ref_width / 2;
    int angle = (int)((unsigned)half_fov << 16) / 360, t, focal, per, i;
    unsigned acc, step;

    t = ea_cos(angle);
    t = t ? fixdiv(ea_sin(angle), t) : 0x11;
    focal = fixdiv((int)((unsigned)ref_half << 16), t);
    per = fixdiv(scale / 2, angle);
    if (half_fov <= 10)
        return;
    g_squash = squash;
    step = (unsigned)fixdiv(0x10000, squash);
    int max_rows = 480 * g_rs;
    for (i = 0, acc = 0; i < max_rows; i++, acc += step)
        g_sky_rows[i] = (unsigned char)((int)acc >> 16);
    g_columns = width;
    /* each column from the middle by its angle, the left half the right's negated */
    for (i = 0; half + i <= width && half >= 0; i++) {
        int a_col = ea_atan2((int)((unsigned)i << 16), focal);
        int v = fixmul(a_col, per);
        int v_fp = (int)(((long long)a_col * ((long long)(scale / 2) << 16)) / angle);
        if (half + i < SKY_STEPS_MAX) {
            g_sky_steps[half + i] = v;
            g_sky_steps_fp[half + i] = v_fp;
        }
        if (half - i >= 0) {
            g_sky_steps[half - i] = -v;
            g_sky_steps_fp[half - i] = -v_fp;
        }
    }
}

void sky_tables(int width, int half_fov, int scale, int squash)
{
    sky_tables_wide(width, width, half_fov, scale, squash);
}

/* a pixel of the picture; outside the family's memory 0, where the original read on */
static unsigned char pixel(const unsigned char *pix, long at)
{
    const unsigned char *p = pix + at;
    return p >= g_fam.file && p < g_fam.file + g_fam.len ? *p : 0;
}

/* the picture's rows from screen row `top` (0x49bdc), from picture column `off` at the
   middle: what falls off one end comes round from the other */
static void strip(const unsigned char *shape, int off, int x, int top)
{
    int w = rd16(shape + 4), h = rd16(shape + 6), n = fixmul(h - 1, g_squash), skip = 0;
    int x0, y0, x1, y1, k, rest, i, j, row = 1;
    const unsigned char *pix = shape + 16;

    raster_clip(&x0, &y0, &x1, &y1);
    if (top < y0) {
        skip = (int)((unsigned)y0 - (unsigned)top);
        top = y0;
        n -= skip;
    }
    if (top + n > y1)
        n = y1 - top;
    k = 0;
    if (g_sky_steps[0] + off < 0) {        /* the left end before the picture's start */
        row++;
        while (k < g_columns && g_sky_steps[k] + off < 0)
            k++;
    } else
        while (k < g_columns && g_sky_steps[k] + off < w)
            k++;
    rest = g_columns - k;
    for (i = 0; i < n && skip + i >= 0 && skip + i < 480 * g_rs; i++) {
        unsigned char *dst;
        if (top + i < y0 || top + i >= y1)
            break;                     /* (a horizon far off the screen: the original
                                          runs past its table of rows) */
        dst = raster_row(top + i) + x;
        long at = (long)(g_sky_rows[skip + i] + row) * w + off;
        for (j = 0; j < k; j++)
            dst[j] = pixel(pix, at + g_sky_steps[j]);
        for (j = 0; j < rest; j++)
            dst[k + j] = pixel(pix, at + g_sky_steps[k + j] - w);
    }
}

static void strip_improved(int off_hi, int x, int top)
{
    int iw = g_isky.w, ih = g_isky.h, ow = g_isky.orig_w, oh = g_isky.orig_h;
    int n = fixmul(oh - 1, g_squash), skip = 0;
    int x0, y0, x1, y1, i, j;
    unsigned step_fp = (unsigned)fixdiv(0x10000, g_squash);
    int max_rows = 480 * g_rs;

    raster_clip(&x0, &y0, &x1, &y1);
    if (top < y0) {
        skip = (int)((unsigned)y0 - (unsigned)top);
        top = y0;
        n -= skip;
    }
    if (top + n > y1)
        n = y1 - top;
    for (i = 0; i < n && skip + i >= 0 && skip + i < max_rows; i++) {
        unsigned char *dst;
        int ty;
        const unsigned char *row_ptr;
        if (top + i < y0 || top + i >= y1)
            break;
        ty = (int)(((long long)(skip + i) * step_fp * ih / oh) >> 16);
        if (ty < 0)
            ty = 0;
        else if (ty >= ih)
            ty = ih - 1;
        row_ptr = g_isky.pixels + (long)ty * iw;
        dst = raster_row(top + i) + x;
        for (j = 0; j < g_columns; j++) {
            int step_hi = (int)(((long long)g_sky_steps_fp[j] * iw / ow) >> 16);
            int tx = (off_hi + step_hi) % iw;
            if (tx < 0)
                tx += iw;
            dst[j] = row_ptr[tx];
        }
    }
}

/* the circuits' ring (NOTES §4.7): 32 points round the track, 16 a turn twice over
   (sky_ring_setup 0x4a64c), and the horizon picture cut in eight panels, the second eight
   the same turned round */
static void ring_points(vec3 p[32])
{
    int k;

    for (k = 0; k < 32; k++) {
        int a = k << 12;

        p[k].x = fixmul(ea_sin(a), g_info.radius_far);
        p[k].y = g_info.vert_far;
        p[k].z = fixmul(ea_cos(a), g_info.radius_far) + g_info.z_far;
    }
}

static void ring_uv(int panel, int w, int h, int uv[8])
{
    int d = (int)((unsigned)(w / 8 - 1) << 16), i = panel & 7, u;

    if (panel < 8) {
        u = (int)((unsigned)(i * w) >> 3 << 16);
        uv[0] = uv[6] = u;
        uv[2] = uv[4] = u + d;
    } else {
        u = (int)((unsigned)((7 - i) * w) >> 3 << 16) + d;
        uv[0] = uv[6] = u;
        uv[2] = uv[4] = u - d;
    }
    uv[1] = uv[3] = 0x10000;
    uv[5] = uv[7] = (h - 2) << 16;
}

/* 0x4ab18: the sky's colour above the ring and the ground's below it, each in two parts
   left and right of the horizon's point, their edges moved by the camera's roll */
static void ring_fill(int roll, const scr2 *pt, int above, int below, const view_window *vw,
                      const road_window *win, int top, int bottom)
{
    int a = roll >> 8, c = ea_cos(a), up, down, right, dy, y_left, y_right, low_left, low_right;

    if (!c)
        return;
    up = fixdiv(above - 1, c) - 4;
    down = fixdiv(below - 1, c) - 4;
    right = win->x + win->w - pt->x;
    dy = fixmul(fixmul(right, fixdiv(ea_sin(a), c)), vw->squash);
    if (dy > 0) {
        y_left = pt->y - up;
        y_right = dy + pt->y - up;
        low_right = pt->y + down;
        low_left = pt->y + down - dy;
    } else {
        dy = -dy;
        y_left = pt->y + dy - up;
        y_right = pt->y - up;
        low_right = pt->y + down - dy;
        low_left = pt->y + down;
    }
    raster_fill(win->x, win->y, right + 4, y_left - win->y, top);
    raster_fill(win->x, low_left, right + 4, win->y + win->h - low_left, bottom);
    raster_fill(pt->x, win->y, right, y_right - win->y + 3, top);
    raster_fill(pt->x, low_right, right, win->y + win->h - low_right, bottom);
}

/* Derive screen-space horizon right vector (rc, rs) in 16.16 directly from camera
   matrix m's transformed world-up vector (m[3], m[4]), handling any roll and 180-deg
   roof flips encoded in pitch. */
static void sky_axes_from_m(const int m[9], int *rc, int *rs)
{
    double ux = (double)m[3], uy = -(double)m[4];
    double len = hypot(ux, uy);

    if (len < 1.0) {
        *rc = 0x10000;
        *rs = 0;
        return;
    }
    *rc = (int)(-uy / len * 65536.0);
    *rs = (int)(ux / len * 65536.0);
}

/* 360-degree rotated sky/ground half-planes through pt using unit horizon right (rc, rs). */
static void sky_fill_rotated(int rc, int rs, const scr2 *pt, const road_window *win, int top_col, int bot_col)
{
    int R = (win->w + win->h) * 2;
    int hx = (int)((long long)rc * R >> 16), hy = (int)((long long)rs * R >> 16);
    int ux = (int)((long long)rs * R >> 16), uy = -(int)((long long)rc * R >> 16);
    int xy[8];

    xy[0] = pt->x - hx;      xy[1] = pt->y - hy;
    xy[2] = pt->x + hx;      xy[3] = pt->y + hy;
    xy[4] = pt->x + hx + ux; xy[5] = pt->y + hy + uy;
    xy[6] = pt->x - hx + ux; xy[7] = pt->y - hy + uy;
    poly_fill(4, xy, poly_solid_rows, top_col);

    xy[4] = pt->x + hx - ux; xy[5] = pt->y + hy - uy;
    xy[6] = pt->x - hx - ux; xy[7] = pt->y - hy - uy;
    poly_fill(4, xy, poly_solid_rows, bot_col);
}

/* Rotate the original strip() horizon directly using off, g_sky_steps[], g_sky_rows[],
   g_squash and cy so it scrolls with yaw identically to the original sky. */
static void strip_rotated(const unsigned char *shape, int off, int rc, int rs, const scr2 *pt,
                          const road_window *win, int plain)
{
    int w = rd16(shape + 4), h = rd16(shape + 6), cy = rd16(shape + 0xa);
    int n = fixmul(h - 1, g_squash), cy_px = cy * g_squash >> 16;
    unsigned char sky_col = shape[16], gnd_col = shape[16 + w * h - 1];
    const unsigned char *pix = shape + 16;
    int half = g_columns / 2, max_row = 480 * g_rs;
    int edge_step = g_columns > 1
                  ? ((g_sky_steps[g_columns - 1] - g_sky_steps[0]) * 256) / (g_columns - 1)
                  : 256;
    int x0, y0, x1, y1, x, y;

    if (w <= 0 || h <= 1)
        return;
    raster_clip(&x0, &y0, &x1, &y1);
    if (x0 < win->x) x0 = win->x;
    if (y0 < win->y) y0 = win->y;
    if (x1 > win->x + win->w) x1 = win->x + win->w;
    if (y1 > win->y + win->h) y1 = win->y + win->h;
    if (x0 >= x1 || y0 >= y1)
        return;

    for (y = y0; y < y1; y++) {
        unsigned char *dst = raster_row(y);
        int dy = y - pt->y;
        int dx0 = x0 - pt->x;
        /* Inverse-rotate (dx, dy) into unrolled horizon space (ux, uy):
           ux =  dx*cos(a) + dy*sin(a)
           uy = -dx*sin(a) + dy*cos(a) */
        int ux_acc = dx0 * rc + dy * rs;
        int uy_acc = -dx0 * rs + dy * rc;
        for (x = x0; x < x1; x++, ux_acc += rc, uy_acc -= rs) {
            int ux = ux_acc >> 16;
            int uy = uy_acc >> 16;
            int row_off = uy + cy_px;
            if (plain) {
                dst[x] = uy >= 0 ? gnd_col : sky_col;
            } else if (row_off < 0) {
                dst[x] = sky_col;
            } else if (row_off >= n || row_off >= max_row) {
                dst[x] = gnd_col;
            } else {
                int idx = half + ux;
                int tx_off;
                int ty = g_sky_rows[row_off] + 1;
                int tx;
                if (idx < 0)
                    tx_off = g_sky_steps[0] + ((idx * edge_step) >> 8);
                else if (idx >= g_columns)
                    tx_off = g_sky_steps[g_columns - 1] + (((idx - (g_columns - 1)) * edge_step) >> 8);
                else
                    tx_off = g_sky_steps[idx];
                tx = (off + tx_off) % w;
                if (tx < 0)
                    tx += w;
                dst[x] = pixel(pix, (long)ty * w + tx);
            }
        }
    }
}

static void strip_rotated_improved(int off_hi, int rc, int rs, const scr2 *pt,
                                   const road_window *win, int plain, int cy)
{
    int iw = g_isky.w, ih = g_isky.h, ow = g_isky.orig_w, oh = g_isky.orig_h;
    int n = fixmul(oh - 1, g_squash), cy_px = cy * g_squash >> 16;
    unsigned char sky_col = g_isky.pixels[0];
    unsigned char gnd_col = g_isky.pixels[(long)iw * ih - 1];
    unsigned step_fp = (unsigned)fixdiv(0x10000, g_squash);
    int half = g_columns / 2, max_row = 480 * g_rs;
    int edge_step_fp = g_columns > 1
                     ? (g_sky_steps_fp[g_columns - 1] - g_sky_steps_fp[0]) / (g_columns - 1)
                     : 0;
    int x0, y0, x1, y1, x, y;

    if (iw <= 0 || ih <= 1)
        return;
    raster_clip(&x0, &y0, &x1, &y1);
    if (x0 < win->x) x0 = win->x;
    if (y0 < win->y) y0 = win->y;
    if (x1 > win->x + win->w) x1 = win->x + win->w;
    if (y1 > win->y + win->h) y1 = win->y + win->h;
    if (x0 >= x1 || y0 >= y1)
        return;

    for (y = y0; y < y1; y++) {
        unsigned char *dst = raster_row(y);
        int dy = y - pt->y;
        int dx0 = x0 - pt->x;
        int ux_acc = dx0 * rc + dy * rs;
        int uy_acc = -dx0 * rs + dy * rc;
        for (x = x0; x < x1; x++, ux_acc += rc, uy_acc -= rs) {
            int ux = ux_acc >> 16;
            int uy = uy_acc >> 16;
            int row_off = uy + cy_px;
            if (plain) {
                dst[x] = uy >= 0 ? gnd_col : sky_col;
            } else if (row_off < 0) {
                dst[x] = sky_col;
            } else if (row_off >= n || row_off >= max_row) {
                dst[x] = gnd_col;
            } else {
                int idx = half + ux;
                int tx_off_fp;
                int ty = (int)(((long long)row_off * step_fp * ih / oh) >> 16);
                int tx_step, tx;
                if (ty < 0)
                    ty = 0;
                else if (ty >= ih)
                    ty = ih - 1;
                if (idx < 0)
                    tx_off_fp = g_sky_steps_fp[0] + idx * edge_step_fp;
                else if (idx >= g_columns)
                    tx_off_fp = g_sky_steps_fp[g_columns - 1] + (idx - (g_columns - 1)) * edge_step_fp;
                else
                    tx_off_fp = g_sky_steps_fp[idx];
                tx_step = (int)(((long long)tx_off_fp * iw / ow) >> 16);
                tx = (off_hi + tx_step) % iw;
                if (tx < 0)
                    tx += iw;
                dst[x] = g_isky.pixels[(long)ty * iw + tx];
            }
        }
    }
}

/* 0x34f1c: a panel's picture on its quad, as two triangles (0 1 2, 2 3 0) */
static void ring_panel(const raster_tex *t, const int uv[8], const int q[8])
{
    int a[6], b[6], xy[6];

    a[0] = uv[0] >> 16; a[1] = uv[1] >> 16; a[2] = uv[2] >> 16;
    a[3] = uv[3] >> 16; a[4] = uv[4] >> 16; a[5] = uv[5] >> 16;
    raster_tri(t, a, q);
    b[0] = uv[4] >> 16; b[1] = uv[5] >> 16; b[2] = uv[6] >> 16;
    b[3] = uv[7] >> 16; b[4] = uv[0] >> 16; b[5] = uv[1] >> 16;
    xy[0] = q[4]; xy[1] = q[5]; xy[2] = q[6]; xy[3] = q[7]; xy[4] = q[0]; xy[5] = q[1];
    raster_tri(t, b, xy);
}

/* sky_ring_draw 0x4ace8: the seven panels ahead between eight of the ring's points, from
   the one 70 degrees left of the heading; the ring's height and its place on the horizon
   from the INFO (scaled to the view), tilted with the camera's roll */
static void ring_draw(int yaw, int roll, const vec3 *pos, const int m[9], const scr2 *pt,
                      const view_window *vw, const road_window *win, int plain)
{
    const unsigned char *shape = g_fam.horizon ? shpi_find(g_fam.horizon, "horz") : 0;
    int start, scale, y_off, height, w, h, top_x, top_y, low_x, low_y, i, screen;
    unsigned char sky_col, gnd_col;
    int improved = use_improved_sky();
    vec3 ring[32], p[8], t;
    scr2 s[8];
    raster_tex tex;

    if (!shape)
        return;
    if (improved) {
        w = g_isky.w;
        h = g_isky.h;
        sky_col = g_isky.pixels[0];
        gnd_col = g_isky.pixels[(long)w * h - 1];
    } else {
        w = rd16(shape + 4);
        h = rd16(shape + 6);
        sky_col = shape[16];
        gnd_col = shape[16 + w * h - 1];
    }
    start = (int)((unsigned)yaw - 0x320000) / 0x100000 % 16;
    if (start < 0)
        start += 16;
    ring_points(ring);
    t.x = (-pos->x >> 10) >> 8;
    t.y = (-pos->y >> 10) >> 8;
    t.z = (-pos->z >> 10) >> 8;
    for (i = 0; i < 8; i++) {
        vec3 q;

        q.x = (ring[start + i].x >> 8) + t.x;
        q.y = (ring[start + i].y >> 8) + t.y;
        q.z = (ring[start + i].z >> 8) + t.z;
        rotate(&q, m, &p[i]);
    }
    project_points(8, p, s, 16);

    int screen_base = g_view_res ? 640 : 320;       /* 0x143e30, 0x143e38; 0x143e40 the left, 0 */
    screen = win->x + win->w;
    scale = vw->squash * vw->w / screen_base;
    y_off = fixmul(scale, g_info.ring_y);
    height = fixmul(scale, g_info.ring_height);
    if (g_road_mirror)
        roll = -roll;
    {
        int up = height - y_off, low = height + y_off;

        if (g_dash_active && (m[3] != 0 || m[4] < 0)) {
            int rc, rs;
            sky_axes_from_m(m, &rc, &rs);
            top_x = (int)((long long)rs * up >> 16);
            top_y = -(int)((long long)rc * up >> 16);
            low_x = (int)((long long)rs * low >> 16);
            low_y = -(int)((long long)rc * low >> 16);
            if (!plain)
                sky_fill_rotated(rc, rs, pt, win, sky_col, gnd_col);
        } else {
            int a = roll >> 8;
            top_x = ea_sin(a) * up >> 16;
            top_y = -(ea_cos(a) * up >> 16);
            low_x = ea_sin(a) * low >> 16;
            low_y = -(ea_cos(a) * low >> 16);
            if (!plain)
                ring_fill(roll, pt, up, low, vw, win, sky_col, gnd_col);
        }
    }
    if (improved) {
        tex.pixels = g_isky.pixels;
        tex.lo = g_isky.pixels;
        tex.hi = g_isky.pixels + (long)w * h;
        tex.w = tex.rowbytes = w;
        tex.h = h;
        tex.see_through = 0;
    } else {
        shape_tex(shape, &tex);
    }
    for (i = 0; i < 7; i++) {
        int panel = start + i, q[8], uv[8];

        q[0] = s[i].x + top_x;      q[1] = s[i].y + top_y;
        q[2] = s[i + 1].x + top_x;  q[3] = s[i + 1].y + top_y;
        q[4] = s[i + 1].x - low_x;  q[5] = s[i + 1].y - low_y;
        q[6] = s[i].x - low_x;      q[7] = s[i].y - low_y;
        /* off the screen to one side, facing away, or too far out */
        if (g_dash_active && (m[3] != 0 || m[4] < 0)) {
            if (p[i].z <= 0 || p[i + 1].z <= 0)
                continue;
        } else if (!g_road_mirror) {
            if ((q[0] > screen && q[2] > screen) || (q[4] < 0 && q[6] < 0)
                || q[0] > q[2] || q[6] > q[4])
                continue;
        } else if ((q[4] > screen && q[6] > screen) || (q[0] < 0 && q[2] < 0)
                   || q[0] < q[2] || q[6] < q[4])
            continue;
        int lim = 0x500 * g_rs * 2;
        if (q[0] <= -lim || q[2] <= -lim || q[4] <= -lim || q[6] <= -lim
            || q[0] >= lim || q[2] >= lim || q[4] >= lim || q[6] >= lim)
            continue;
        if (!plain) {
            ring_uv(g_info.last_used && (panel >> 3 & 1) ? 8 + (panel & 7) : panel & 7, w, h, uv);
            ring_panel(&tex, uv, q);
        } else {
            /* the F4 sky: above the ring's line the sky's colour, below it the ground's */
            int xy[8];

            xy[0] = s[i].x;     xy[1] = win->y;
            xy[2] = s[i + 1].x; xy[3] = win->y;
            xy[4] = s[i + 1].x; xy[5] = s[i + 1].y;
            xy[6] = s[i].x;     xy[7] = s[i].y;
            poly_fill(4, xy, poly_solid_rows, sky_col);
            xy[1] = xy[3] = win->y + win->h;
            poly_fill(4, xy, poly_solid_rows, gnd_col);
        }
    }
}

void sky_draw(int yaw, int roll, const vec3 *pos, const int m[9], const view_window *vw,
              const road_window *win, int plain)
{
    const unsigned char *shape;
    int a = yaw >> 14, w, h, cy, top, bottom, off, flipped = 0;
    vec3 d, v;
    scr2 s;

    /* where the horizon is: a point far ahead along the heading, on the screen */
    d.x = (int)((unsigned)fix_sin(a) << 8) >> g_view.far_shift;
    d.y = 0;
    d.z = (int)((unsigned)fix_cos(a) << 8) >> g_view.far_shift;
    rotate(&d, m, &v);
    if (g_dash_active && v.z < 0) {
        v.x = -v.x;
        v.y = -v.y;
        v.z = -v.z;
        flipped = 1;
    }
    project_points(1, &v, &s, 16);

    /* the circuits (and CL3, AL3): the ring, if it has a height (0x4a9d0) */
    if (g_info.ring_type) {
        if (g_info.height_far > 0)
            ring_draw(yaw, roll, pos, m, &s, vw, win, plain);
        return;
    }
    shape = g_fam.horizon ? shpi_find(g_fam.horizon, "horz") : 0;
    if (!shape)
        return;
    w = rd16(shape + 4);
    h = rd16(shape + 6);
    cy = rd16(shape + 0xa);
    if (use_improved_sky()) {
        long long yaw_scaled = (long long)(g_road_mirror ? -yaw : yaw) * 5 * g_isky.w / g_isky.orig_w;
        int off_hi = (int)((yaw_scaled >> 16) % g_isky.w);
        unsigned char sky_col = g_isky.pixels[0];
        unsigned char gnd_col = g_isky.pixels[(long)g_isky.w * g_isky.h - 1];
        if (flipped)
            off_hi = (off_hi + g_isky.w / 2) % g_isky.w;
        if (off_hi < 0)
            off_hi += g_isky.w;
        if (g_dash_active && (m[3] != 0 || m[4] < 0)) {
            int rc, rs;
            if (v.z <= 0) {
                s.x = win->x + win->w / 2;
                s.y = win->y + win->h / 2;
            }
            sky_axes_from_m(m, &rc, &rs);
            strip_rotated_improved(off_hi, rc, rs, &s, win, plain, cy);
            return;
        }
        if (plain)
            h = cy = 0;
        top = s.y - (cy * g_squash >> 16);
        bottom = top + ((h - 1) * g_squash >> 16);
        raster_fill(win->x, win->y, win->w, top, sky_col);
        if (!plain)
            strip_improved(off_hi, win->x, top);
        raster_fill(win->x, bottom, win->w, win->y + win->h - bottom, gnd_col);
        return;
    }
    off = (fixmul(g_road_mirror ? -yaw : yaw, 0x50000) >> 16) % w;
    if (flipped)
        off = (off + w / 2) % w;
    if (off < 0)
        off += w;
    if (g_dash_active && (m[3] != 0 || m[4] < 0)) {
        int rc, rs;
        if (v.z <= 0) {
            s.x = win->x + win->w / 2;
            s.y = win->y + win->h / 2;
        }
        sky_axes_from_m(m, &rc, &rs);
        strip_rotated(shape, off, rc, rs, &s, win, plain);
        return;
    }
    if (plain)
        h = cy = 0;
    top = s.y - (cy * g_squash >> 16);
    bottom = top + ((h - 1) * g_squash >> 16);
    raster_fill(win->x, win->y, win->w, top, shape[16]);
    if (!plain)
        strip(shape, off, win->x, top);
    raster_fill(win->x, bottom, win->w, win->y + win->h - bottom, shape[16 + rd16(shape + 4) * rd16(shape + 6) - 1]);
}

void sky_behind(int yaw, int pitch, int node, int lens_h, int dy, int width, int height)
{
    int type = node_ptr((int)((unsigned)(node - 3) & g_track.node_mask))[7];
    int across, row, step, w, tile, bottom, flip = 0, xy[8];
    const unsigned char *shape;
    unsigned char sky_col, gnd_col;
    int improved = use_improved_sky();
    raster_tex t;

    if (type == 4 || type == 7 || type == 9) {
        raster_fill(0, 0, width, height, g_hud_colour[12]);
        return;
    }
    if (type == 8) {
        raster_fill(0, 0, width, height, g_hud_colour[3]);
        return;
    }
    across = -(((int)((unsigned)yaw * 2) >> 16) + 0x100) & 0x1ff;
    row = (int)((unsigned)pitch << 2) >> 16;
    if (row > 0x200)
        row -= 0x400;
    if (g_view_res)
        row = row * 480 / 200;
    row += lens_h / 2 + dy;
    shape = g_fam.horizon ? shpi_find(g_fam.horizon, "horz") : 0;
    if (!shape)
        return;
    if (improved) {
        sky_col = g_isky.pixels[0];
        gnd_col = g_isky.pixels[(long)g_isky.w * g_isky.h - 1];
    } else {
        sky_col = shape[16];
        gnd_col = shape[16 + rd16(shape + 4) * rd16(shape + 6) - 1];
    }
    if (g_full_mirror) {
        raster_fill(0, 0, width, height, sky_col);
        return;
    }
    w = rd16(shape + 4);
    step = 0x1000000 / w;
    if (!g_view_res) {
        step /= 2;
        across /= 2;
    }
    tile = fixmul(step, w);
    bottom = fixmul(step, rd16(shape + 6) - 1);
    row -= fixmul(step, rd16(shape + 0xa));
    if (config_word(CFG_TRACK) == 5)
        row = -17;
    raster_fill(0, 0, width, row, sky_col);
    while (across > width) {
        across -= tile;
        flip ^= 1;
    }
    if (improved) {
        t.pixels = g_isky.pixels;
        t.lo = g_isky.pixels;
        t.hi = g_isky.pixels + (long)g_isky.w * g_isky.h;
        t.w = t.rowbytes = g_isky.w;
        t.h = g_isky.h;
        t.see_through = 0;
    } else {
        shape_tex(shape, &t);
    }
    for (; across > -tile; across -= tile, flip ^= 1) {
        int turned = g_info.last_used && flip;
        xy[0] = xy[6] = turned ? across + tile : across;
        xy[2] = xy[4] = turned ? across : across + tile;
        xy[1] = xy[3] = row;
        xy[5] = xy[7] = row + bottom;
        raster_quad_whole(&t, xy);
    }
    raster_fill(0, row + bottom, width, height - row + bottom, gnd_col);
}

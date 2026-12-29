/* The road painted, far to near (NOTES §4.7). A section kind's record (0xf61bc + 0x4c ×
   kind, in NFS_DOS.EXE) lists its quads, 11 bytes each at 0xf4880: four corners among the
   section's points, the strip across the road, the tile (how the strip's texture is cut)
   and how many road rows the quad closes. After a quad that closes rows come the row's
   roadside walls, the objects standing on it and the cars on it. */
#include "roaddraw.h"
#include "exe.h"
#include "track.h"
#include "trackfam.h"
#include "model.h"
#include "view.h"
#include <stddef.h>
#include <stdlib.h>

road_painters g_road_paint = { quad_view, paint_whole, paint_picture, road_wall, road_model, 0, 0, 0 };
int g_model_wide;
int g_road_steps;
int g_scene_dist = 1;
int g_full_mirror;
int g_dash_active;
int g_cam_rolled;
static road_state *g_road_cur = &g_road;
static int g_road_back_wall;

#define RECORDS 0xfcf89        /* SE: 0xf61bc; +0 points (far), +4 quads, +0x48 first quad */
#define RECORD_BYTES 0x4c
#define QUADS 0xfb650          /* SE: 0xf4880; 11 bytes each */
#define NEAR_VARIANT 0xfb448   /* SE: 0xf4690 */
#define FAR_VARIANT 0xfb4c0    /* SE: 0xf4708 */
#define BEHIND_VARIANT 0xfb42c /* SE: 0xf467c */
#define OBJ_VARIANT 0xfb3b4    /* SE: 0xf4604 */
#define OBJ_VARIANT_B 0xfb33c  /* SE: 0xf458c */
#define NEAR_TRIPLES 0xfd871   /* SE: 0xf6b08 */
#define FAR_TRIPLES 0xfd895    /* SE: 0xf6b2c */
#define MIN_Z 0x86             /* an object nearer than this is not painted */

static int rd32(const unsigned char *p)
{
    return (int)((unsigned)p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24);
}

static int rd16(const unsigned char *p)
{
    return (short)(p[0] | p[1] << 8);
}

static int table_byte(unsigned at, int i)
{
    const unsigned char *p = exe_at(at + (unsigned)i, 1);
    return p ? *p : 0;
}

void shape_tex(const unsigned char *shape, raster_tex *t)
{
    t->pixels = shape + 16;
    t->lo = g_fam.file;
    t->hi = g_fam.file + g_fam.len;
    t->w = t->rowbytes = rd16(shape + 4);
    t->h = rd16(shape + 6);
    t->see_through = shape[0] == 0x45;
}

void paint_whole(const unsigned char *shape, const scr2 s[4])
{
    raster_tex t;
    if (!shape)
        return;
    shape_tex(shape, &t);
    raster_quad_whole(&t, (const int *)s);
}

/* 0x35090 → 0x91bf0: the corners on the picture's own, to its last 1/65536 */
void paint_picture(const unsigned char *shape, const scr2 s[4])
{
    raster_tex t;
    int uv[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    if (!shape)
        return;
    shape_tex(shape, &t);
    uv[2] = uv[4] = (int)((unsigned)t.w << 16) - 1;
    uv[5] = uv[7] = (int)((unsigned)t.h << 16) - 1;
    g_paint(&t, uv, (const int *)s);
}

/* --- the roadside objects --- */

static const unsigned char *placement(int i)
{
    return g_track.placements + i * 16;
}

static unsigned char *picture_slot(int i)
{
    return i >= 0 && i < ROADSIDE_PICTURES * 4 ? g_fam.picture[i / 4][i % 4] : 0;
}

void road_objects_start(void)
{
    road_state *r = &g_road;
    if (r->xsets > 800)
        r->xsets = 0;
    if (r->xsets <= 0 || g_track.nplacements <= 0) {
        r->xnode = -1;
        return;
    }
    r->xnext = (r->xfirst + r->xsets - 1) % g_track.nplacements;
    r->xcursor = r->xcount;
    r->xnode = rd32(placement(r->xnext));
}

static int g_left, g_top, g_right, g_bottom;   /* 0x143da4, 0x143da8, 0x143da0, 0x143d9c */

/* 0x59430: a picture's corners within the viewport plus a scaled horizontal guard */
static int near_enough(const scr2 *s)
{
    int lim = 0x800 * g_rs;
    int lo = g_left - lim;
    int hi = g_right + lim;
    int i;
    for (i = 0; i < 4; i++)
        if (s[i].x > hi || s[i].x < lo)
            return 0;
    return 1;
}

static int far_enough(int first, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (g_road_cur->xview[first + i].z < MIN_Z)
            return 0;
    return 1;
}

/* the next object back (0x59490), its points the last ones gathered: a 3D model, one
   picture, or a board and its side at a right angle. Then the cursor goes back by one */
static void draw_object(int row, int draw)
{
    road_state *r = g_road_cur;
    const unsigned char *pl = placement(r->xnext), *k = g_track.objects + pl[4] * 16;
    int node = rd32(pl);

    if (k[1] == 1) {
        vec3 pos;
        r->xcursor--;
        pos = r->xworld[r->xcursor];
        if (g_road_paint.model)
            g_road_paint.model(k[2], &pos, (pl[5] << 16) + (int)((unsigned)rd16(node_ptr(r->xnode) + 0x18) << 10));
    } else {
        int obj_row = row < 0 ? 0 : row > 115 ? 115 : row;
        r->xcursor -= k[1];
        if (draw && r->xcursor >= 0 && far_enough(r->xcursor, 4)) {
            scr2 *o = &r->xscreen[r->xcursor], *s = o, turned[4], side[4];
            if (k[1] == 4) {
                int v = table_byte(pl[8] ? OBJ_VARIANT_B : OBJ_VARIANT, obj_row), i = k[2] + v;
                if (k[0] & 4 && k[8] && k[9])  /* animated: k[8] frames of k[9] steps */
                    i += g_road_steps / k[9] % k[8] * 4;
                if (near_enough(s))
                    g_road_paint.whole(picture_slot(i), s);
            } else if (k[1] == 6 && far_enough(r->xcursor + 4, 2)) {
                int v = table_byte(OBJ_VARIANT, obj_row);
                if (k[0] & 1) {        /* the board turned round */
                    turned[0] = s[1];
                    turned[1] = s[2];
                    turned[2] = s[3];
                    turned[3] = s[0];
                    s = turned;        /* (the original's side then reads past its copy) */
                }
                if (near_enough(s))
                    g_road_paint.picture(picture_slot(k[2] + v), s);
                if (k[0] & 2) {
                    side[0] = o[4];
                    side[1] = o[5];
                    side[2] = s[2];
                    side[3] = s[1];
                } else {
                    side[0] = s[1];
                    side[1] = o[4];
                    side[2] = o[5];
                    side[3] = s[2];
                }
                if (near_enough(side))
                    g_road_paint.picture(picture_slot(k[3] + v), side);
            }
        }
    }

    if (--r->xnext < 0) {
        r->xnext = g_track.nplacements - 1;
        r->xnode = g_track.loop ? rd32(placement(r->xnext)) : -1;
        if (r->xnode == node)
            r->xnode = -1;
    } else
        r->xnode = rd32(placement(r->xnext));
}

/* --- the road's quads --- */

int g_road_mirror;

/* 0x961f0 through 0x58eec: which way round three corners go (the mirror reverses them) */
static int area(const scr2 *s, unsigned triple)
{
    int i0 = exe_i32(triple), i1 = exe_i32(triple + 4), i2 = exe_i32(triple + 8), t;
    const scr2 *a, *b, *c;
    if (g_road_mirror) {
        t = i0;
        i0 = i2;
        i2 = t;
    }
    a = &s[i0];
    b = &s[i1];
    c = &s[i2];
    return (int)((unsigned)(c->y - b->y) * (unsigned)(a->x - b->x) -
                 (unsigned)(c->x - b->x) * (unsigned)(a->y - b->y));
}

/* facing the camera: the strips left of the middle (< 5) one way round, the right ones
   the other, on any of n triples */
static int facing(const scr2 *s, int strip, unsigned triples, int n)
{
    int i, a;
    for (i = 0; i < n; i++) {
        a = area(s, triples + 12 * (unsigned)i);
        if (strip < 5 ? a < 0 : a > 0)
            return 1;
    }
    return 0;
}

static int near_variant(int row)
{
    if ((g_dash_active || g_road_back_wall) && row < 6)
        return 0;
    return table_byte(NEAR_VARIANT, row < 0 ? 0 : row);
}

/* a near quad (0x58f70): not wholly beside the window, nor with its near side below it */
static int near_visible(const vec3 *const p[4], const scr2 *s, int strip, int near_z)
{
    int i, right = 1, left = 1;
    if (g_dash_active) {
        if (p[0]->z < near_z && p[1]->z < near_z && p[2]->z < near_z && p[3]->z < near_z)
            return 0;
        if (p[0]->z < near_z || p[1]->z < near_z || p[2]->z < near_z || p[3]->z < near_z)
            return 1;
        for (i = 0; i < 4; i++) {
            if (g_right >= s[i].x)
                right = 0;
            if (g_left <= s[i].x)
                left = 0;
        }
        if (right || left
            || (g_bottom < s[0].y && g_bottom < s[1].y && g_bottom < s[2].y && g_bottom < s[3].y))
            return 0;
        return g_cam_rolled ? 1 : facing(s, strip, NEAR_TRIPLES, 3);
    }
    for (i = 0; i < 4; i++) {
        if (g_right >= s[i].x)
            right = 0;
        if (g_left <= s[i].x)
            left = 0;
    }
    if (right || left || (g_bottom < s[0].y && g_bottom < s[3].y))
        return 0;
    return facing(s, strip, NEAR_TRIPLES, 3);
}

/* a far quad (0x590b0): not wholly to one side of the raster's window */
static int far_visible(const scr2 *s, int strip)
{
    return !raster_outcode(4, (const int *)s)
        && (g_cam_rolled || facing(s, strip, FAR_TRIPLES, 2));
}

/* --- the walls --- */

static int g_near;             /* the view's near plane ([0x143dfc] +4) while painting */

/* 0x591a4: a point of the world into the view (its offset from the camera >> the shift,
   turned) and onto the screen, moved onto the near plane first when nearer (for its
   projection only) */
static void wall_point(const vec3 *w, vec3 *view, scr2 *s)
{
    int shift = g_view.far_shift;
    vec3 d;

    d.x = (int)((unsigned)w->x - (unsigned)g_road_cur->cam.x) >> shift;
    d.y = (int)((unsigned)w->y - (unsigned)g_road_cur->cam.y) >> shift;
    d.z = (int)((unsigned)w->z - (unsigned)g_road_cur->cam.z) >> shift;
    rotate(&d, g_road_cur->cam_m, view);
    if (view->z < g_near) {
        vec3 c = *view;
        move_to_near(&c, g_near);
        project_points(1, &c, s, 16);
    } else
        project_points(1, view, s, 16);
}

void road_wall(const unsigned char *pair, int node, int first, const unsigned char *tile,
               int variant, int side, int flag)
{
    road_state *r = g_road_cur;
    int a = first + pair[0], b = first + pair[1], high = flag ? 0x20000 : 0xe666, size;
    vec3 top_a, top_b, view_a, view_b;
    const vec3 *p[4];
    scr2 s[4];
    unsigned char *shape;

    (void)node;
    if (g_road_back_wall ? (r->view[a].z < g_near && r->view[b].z < g_near)
                         : (r->view[b].z < g_near))
        return;
    /* its corners: the two tops, then the road's points under them */
    top_b = r->world[b];
    top_b.y += high;
    top_a = r->world[a];
    top_a.y += high;
    wall_point(&top_b, &view_b, &s[0]);
    wall_point(&top_a, &view_a, &s[1]);
    s[2] = r->screen[a];
    s[3] = r->screen[b];
    p[0] = &view_b;
    p[1] = &view_a;
    p[2] = &r->view[a];
    p[3] = &r->view[b];
    if (raster_outcode(4, (const int *)s))
        return;
    size = rd32(tile + 8) + variant;
    shape = side >= 0 && side < ROAD_TEXTURES && size >= 0 && size < 8 ? g_fam.texture[side][size] : 0;
    if (!shape)
        return;
    if (rd32(tile + 8))
        g_road_paint.picture(shape, s);
    else {
        raster_tex t;
        shape_tex(shape, &t);
        if (g_road_back_wall)
            quad_view_back(&t, rd32(tile), 0, rd32(tile + 4), 0, p, s, g_near);
        else
            g_road_paint.quad(&t, rd32(tile), 0, rd32(tile + 4), 0, p, s, g_near);
    }
}

/* --- the 3D objects --- */

void road_model(int k, const vec3 *pos, int angle)
{
    model *md;
    int turn[9], m[9], side;
    vec3 d, v;

    if (k < 0 || k >= g_fam.nmodels)
        return;
    md = &g_fam.models[k];
    model_turn(1, angle >> 14, turn);
    d.x = (int)((unsigned)pos->x - (unsigned)g_road_cur->cam.x) >> 12;
    d.y = (int)((unsigned)pos->y - (unsigned)g_road_cur->cam.y) >> 12;
    d.z = (int)((unsigned)pos->z - (unsigned)g_road_cur->cam.z) >> 12;
    rotate(&d, g_road_cur->cam_m, &v);
    /* behind, too far, or off to the side (twice as far out in City 3) */
    {
        int max_z = 0x1f40 * g_scene_dist;
        if (v.z < -0x40 || v.z > max_z)
            return;
    }
    {
        int x0, y0, x1, y1, half_w;
        long long z_lim = v.z;

        raster_clip(&x0, &y0, &x1, &y1);
        half_w = g_view.cx - x0;
        if (x1 - g_view.cx > half_w)
            half_w = x1 - g_view.cx;
        if (v.z > 0 && g_view.focal > 0) {
            long long wide_lim = (long long)v.z * half_w * 2 / g_view.focal;
            if (wide_lim > z_lim)
                z_lim = wide_lim;
        }
        side = abs(g_model_wide ? v.x / 2 : v.x);
        if ((long long)side > z_lim && abs(v.x) > 0x500)
            return;
    }
    if (v.z < 0x219)
        md->flags |= 2;
    else
        md->flags &= ~2u;
    mat_mul(turn, g_road_cur->cam_m, m);   /* (0x839f8) */
    /* draw_model 0x666b0: placed, turned, onto the screen, sorted and painted whole */
    model_place(md, m, &v);
    model_sort(md, md->count, md->list);
    model_draw(md, md->count, md->list);
}

/* where the walls and the objects and cars of a quad's rows go: rows closes, the row's
   node going back one each */
typedef struct {
    int row_node, row, variant, first;
    const unsigned char *rec, *sec, *quad;
} rows_state;

static void walls(rows_state *st, const unsigned char *tile)
{
    int f = st->sec[1], side = (f & 0x1f) + 0x20;
    if (!g_road_paint.roadside)
        return;
    if (f & 0x80)
        g_road_paint.roadside(st->rec + 0x10 + (st->row_node & 3) * 2, st->row_node, st->first,
                              tile, st->variant, side, (f & 0x20) == 0);
    if (f & 0x40)
        g_road_paint.roadside(st->rec + 8 + (st->row_node & 3) * 2, st->row_node, st->first,
                              tile, st->variant, side, (f & 0x20) == 0);
}

static void cars(int node)
{
    if (g_road_paint.cars)
        g_road_paint.cars(node & (int)g_track.node_mask);
}

/* the quads of one section, the last first (from the camera's side) */
static const unsigned char *section_quads(rows_state *st, unsigned kind, int *n)
{
    const unsigned char *rec = exe_at(RECORDS + kind * RECORD_BYTES, RECORD_BYTES);
    if (!rec)
        return 0;
    st->rec = rec;
    *n = rd32(rec + 4);
    return exe_at(QUADS + (unsigned)(rd32(rec + 0x48) + *n - 1) * 11, 11);
}

/* a quad's tile (a pointer in the program): +0 the texture's columns shift, +4 which
   column, +8 the first of its sizes */
static const unsigned char *quad_tile(const unsigned char *q)
{
    return exe_at((unsigned)rd32(q + 6), 12);
}

static unsigned char *quad_texture(const rows_state *st, const unsigned char *q,
                                   const unsigned char *tile)
{
    int row = st->sec[2 + q[4]], size = rd32(tile + 8) + st->variant;
    return row < ROAD_TEXTURES && size >= 0 && size < 8 ? g_fam.texture[row][size] : 0;
}

/* the sections from `drawn` - 1 ahead down to `near` (0x59d3c): quads whose far corner
   is in front, painted whole */
static int far_variant_idx(int row)
{
    int idx = row / 4;
    return idx < 0 ? 0 : idx > 28 ? 28 : idx;
}

static void far_sections(int drawn, int node, int nearer)
{
    road_state *r = &g_road;
    int first = r->count - 11, row = 4 * drawn - 4, sec = node / 4 + drawn - 1, i, n;
    rows_state st;

    st.row = 4 * drawn + 3 - (node & 3);
    st.variant = table_byte(FAR_VARIANT, far_variant_idx(st.row));
    st.row_node = (int)((unsigned)((node & ~3) + 4 * drawn - 1) & g_track.node_mask);
    /* (0x143e60, a bit for the row, is set here for 0x5a0a8, not taken in a race) */
    while (row >= 4 * nearer) {
        unsigned kind = r->sec[(unsigned)sec & r->sec_mask].kind;
        const unsigned char *q = section_quads(&st, kind, &n);
        if (!q)
            return;
        first -= rd32(st.rec);
        st.first = first;
        st.sec = track_section(sec);
        for (i = n - 1; i >= 0; i--, q -= 11) {
            const unsigned char *tile = quad_tile(q);
            scr2 s[4];
            int c, j;
            if (first < 0 || !tile)
                return;
            for (j = 0; j < 4; j++)
                s[j] = r->screen[first + q[j]];
            if (far_visible(s, q[4]) && r->view[first + q[3]].z > 0)
                g_road_paint.whole(quad_texture(&st, q, tile), s);
            if (!q[10])
                continue;
            walls(&st, tile);
            for (c = q[10]; c > 0; c--) {
                while (st.row_node == r->xnode)
                    draw_object(st.row, 1);
                cars(st.row_node + 1);
                st.row_node = (int)((unsigned)(st.row_node - 1) & g_track.node_mask);
            }
            st.row -= q[10];
            row -= q[10];
            st.variant = table_byte(FAR_VARIANT, far_variant_idx(st.row));
        }
        sec = st.row_node >> 2;
    }
}

void road_draw(int drawn, int node, int near_z, const road_window *win)
{
    road_state *r = &g_road;
    int nearer = drawn > 4 ? 4 : drawn, first, sec, k, i, n;
    rows_state st;

    g_near = near_z;
    g_left = win->x;
    g_top = win->y;
    g_right = win->x + win->w;
    g_bottom = win->y + win->h;
    far_sections(drawn, node, nearer);

    first = r->count - 11 - (drawn - nearer) * 11;
    st.row = 4 * nearer + 3 - (node & 3);
    st.variant = near_variant(st.row);
    sec = (int)((unsigned)(node / 4 + nearer - 1) & r->sec_mask);
    st.row_node = (int)((unsigned)((node & ~3) + 4 * nearer - 1) & g_track.node_mask);
    for (k = nearer - 1; k >= 0; k--, sec = (int)((unsigned)(sec - 1) & r->sec_mask)) {
        const road_section *rs = &r->sec[(unsigned)sec & r->sec_mask];
        const unsigned char *q = section_quads(&st, rs->kind, &n);
        if (!q)
            break;
        first -= rs->points;
        st.first = first;
        st.sec = track_section(sec);
        for (i = n - 1; i >= 0; i--, q -= 11) {
            const unsigned char *tile = quad_tile(q);
            const vec3 *p[4];
            scr2 s[4];
            int c, j;
            if (first < 0 || !tile)
                return;
            for (j = 0; j < 4; j++) {
                s[j] = r->screen[first + q[j]];
                p[j] = &r->view[first + q[j]];
            }
            if (near_visible(p, s, q[4], near_z)) {
                unsigned char *shape = quad_texture(&st, q, tile);
                if (shape) {
                    raster_tex t;
                    shape_tex(shape, &t);
                    g_road_paint.quad(&t, rd32(tile), 0, rd32(tile + 4), 0, p, s, near_z);
                }
            }
            if (!q[10])
                continue;
            walls(&st, tile);
            for (c = q[10]; c > 0; c--) {
                while (st.row_node == r->xnode)
                    draw_object(st.row, 1);
                if (g_road_paint.car_row)
                    g_road_paint.car_row(node, st.row_node, &s[0], &s[3]);
                cars(st.row_node + 1);
                st.row_node = (int)((unsigned)(st.row_node - 1) & g_track.node_mask);
                /* objects marked at +8 wait for the next row */
                while (r->xnode == st.row_node && !placement(r->xnext)[8])
                    draw_object(st.row, 1);
            }
            st.row -= q[10];
            st.variant = near_variant(st.row);
        }
    }
    cars(st.row_node + 1);
    /* (with 0x143dcc, 0x5a0a8 after: not in a race) */
}

/* a quad in the mirror (0x59134): not wholly beside the window, nor with its far side
   below it */
static int behind_visible(const scr2 *s)
{
    if (s[0].x < g_left && s[1].x < g_left && s[2].x < g_left && s[3].x < g_left)
        return 0;
    if (s[0].x > g_right && s[1].x > g_right && s[2].x > g_right && s[3].x > g_right)
        return 0;
    return g_bottom >= s[1].y || g_bottom >= s[2].y;
}

static void cars_behind(int row)
{
    if (g_road_paint.cars_behind)
        g_road_paint.cars_behind(g_track.loop ? (int)((unsigned)row & g_track.node_mask)
                                              : (row < 0 ? 0 : row));
}

void road_draw_behind(int drawn, int node, int near_z, const road_window *win)
{
    road_state *r = &g_road;
    int sec = (int)((unsigned)((node + 3) / 4 - drawn) & g_track.sec_mask), row, k, i, n, c, end, rem;
    const scr2 *screen = r->bscreen;
    const vec3 *view = r->bview;
    rows_state st;

    if (drawn <= 0)
        return;
    g_left = win->x;
    g_top = win->y;
    g_right = win->x + win->w;
    g_bottom = win->y + win->h;
    if (!g_track.loop && sec < 0)
        sec = 0;
    row = sec * 4;
    for (k = drawn - 1; k >= 0; k--, screen += 11, view += 11) {
        const unsigned char *q = section_quads(&st, r->sec[(unsigned)sec & g_track.sec_mask].behind, &n);
        int far_sec = k >= 4;

        if (!q)
            return;
        st.variant = far_sec ? table_byte(FAR_VARIANT, far_variant_idx(4 * k))
                             : exe_i32(BEHIND_VARIANT + 4 * k);
        st.sec = track_section(sec);
        for (i = n - 1; i >= 0; i--, q -= 11) {
            const unsigned char *tile = quad_tile(q);
            const vec3 *p[4];
            scr2 s[4];
            int j, ok = 1;

            if (!tile)
                return;
            for (j = 0; j < 4; j++) {
                if (k >= 2 && view[q[j]].z <= 0) {
                    ok = 0;
                    break;
                }
                s[j] = screen[q[j]];
            }
            if (ok && behind_visible(s)) {
                unsigned char *shape = quad_texture(&st, q, tile);
                if (shape) {
                    if (far_sec)
                        g_road_paint.whole(shape, s);
                    else {
                        raster_tex t;
                        for (j = 0; j < 4; j++)
                            p[j] = &view[q[j]];
                        shape_tex(shape, &t);
                        quad_mirror(&t, rd32(tile), 0, rd32(tile + 4), 0, p, s, near_z);
                    }
                }
            }
        }
        for (c = 0; c < 4; c++) {
            cars_behind(row);
            row = (int)((unsigned)(row + 1) & g_track.node_mask);
        }
        sec = (int)((unsigned)(sec + 1) & g_track.sec_mask);
    }
    end = (int)((unsigned)(node + 1) & g_track.node_mask);
    rem = (end >= row) ? (end - row) : (g_track.length * 4 - row + end);
    if (rem >= 0 && rem <= 8)
        for (c = 0; c <= rem; c++) {
            cars_behind(row);
            row = (int)((unsigned)(row + 1) & g_track.node_mask);
        }
}

static int near_visible_back(const vec3 *const p[4], const scr2 *s, int strip, int near_z)
{
    int i, right = 1, left = 1;
    if (p[0]->z < near_z && p[1]->z < near_z && p[2]->z < near_z && p[3]->z < near_z)
        return 0;
    if (p[0]->z < near_z || p[1]->z < near_z || p[2]->z < near_z || p[3]->z < near_z)
        return 1;
    for (i = 0; i < 4; i++) {
        if (g_right >= s[i].x)
            right = 0;
        if (g_left <= s[i].x)
            left = 0;
    }
    if (right || left
        || (g_bottom < s[0].y && g_bottom < s[1].y && g_bottom < s[2].y && g_bottom < s[3].y))
        return 0;
    return g_cam_rolled ? 1 : facing(s, strip, NEAR_TRIPLES, 3);
}

static void draw_object_fwd(int row, int draw, int *xrem)
{
    road_state *r = g_road_cur;
    const unsigned char *pl = placement(r->xnext), *k = g_track.objects + pl[4] * 16;
    int node = rd32(pl);

    if (k[1] == 1) {
        vec3 pos = r->xworld[r->xcursor];
        r->xcursor++;
        if (g_road_paint.model)
            g_road_paint.model(k[2], &pos, (pl[5] << 16) + (int)((unsigned)rd16(node_ptr(r->xnode) + 0x18) << 10));
    } else {
        int obj_row = row < 0 ? 0 : row > 115 ? 115 : row;
        int base_cur = r->xcursor;
        r->xcursor += k[1];
        if (draw && base_cur >= 0 && base_cur + k[1] <= r->xcount && far_enough(base_cur, 4)) {
            scr2 *o = &r->xscreen[base_cur], *s = o, turned[4], side[4];
            if (k[1] == 4) {
                int v = table_byte(pl[8] ? OBJ_VARIANT_B : OBJ_VARIANT, obj_row), i = k[2] + v;
                if (k[0] & 4 && k[8] && k[9])
                    i += g_road_steps / k[9] % k[8] * 4;
                if (near_enough(s))
                    g_road_paint.whole(picture_slot(i), s);
            } else if (k[1] == 6 && far_enough(base_cur + 4, 2)) {
                int v = table_byte(OBJ_VARIANT, obj_row);
                if (k[0] & 1) {
                    turned[0] = s[1];
                    turned[1] = s[2];
                    turned[2] = s[3];
                    turned[3] = s[0];
                    s = turned;
                }
                if (near_enough(s))
                    g_road_paint.picture(picture_slot(k[2] + v), s);
                if (k[0] & 2) {
                    side[0] = o[4];
                    side[1] = o[5];
                    side[2] = s[2];
                    side[3] = s[1];
                } else {
                    side[0] = s[1];
                    side[1] = o[4];
                    side[2] = o[5];
                    side[3] = s[2];
                }
                if (near_enough(side))
                    g_road_paint.picture(picture_slot(k[3] + v), side);
            }
        }
    }

    (*xrem)--;
    if (*xrem <= 0) {
        r->xnode = -1;
        return;
    }
    if (++r->xnext != g_track.nplacements)
        r->xnode = rd32(placement(r->xnext));
    else {
        r->xnext = 0;
        r->xnode = g_track.loop ? rd32(placement(0)) : -1;
        if (r->xnode == node)
            r->xnode = -1;
    }
}

void road_draw_back(int node, int near_z, const road_window *win, int include_base)
{
    road_state *r = &g_road_back;
    int xrem, k, i, n, c;
    rows_state st;

    if (r->drawn < 0 || r->count <= 0)
        return;
    g_road_cur = r;
    g_road_back_wall = 1;
    g_near = near_z;
    g_left = win->x;
    g_top = win->y;
    g_right = win->x + win->w;
    g_bottom = win->y + win->h;

    r->xnext = r->xfirst;
    r->xcursor = 0;
    xrem = r->xsets;
    r->xnode = (xrem > 0 && g_track.nplacements > 0) ? rd32(placement(r->xnext)) : -1;

    for (k = r->drawn; k >= (include_base ? 0 : 1); k--) {
        int sec = (int)((unsigned)(r->base - k) & r->sec_mask);
        const road_section *rs = &r->sec[(unsigned)sec & r->sec_mask];
        const unsigned char *rec = exe_at(RECORDS + (unsigned)rs->kind * RECORD_BYTES, RECORD_BYTES);
        const unsigned char *q;
        int is_far = (k >= 4);

        if (!rec)
            break;
        n = rd32(rec + 4);
        q = exe_at(QUADS + (unsigned)rd32(rec + 0x48) * 11, 11);
        if (!q)
            break;
        st.rec = rec;
        st.first = rs->a;
        st.sec = track_section(sec);
        st.row_node = (int)((unsigned)(sec * 4) & g_track.node_mask);
        st.row = 4 * k + (node & 3);
        st.variant = is_far ? table_byte(FAR_VARIANT, far_variant_idx(4 * k))
                            : near_variant(st.row);

        for (i = 0; i < n; i++, q += 11) {
            const unsigned char *tile = quad_tile(q);
            const vec3 *p[4];
            scr2 s[4];
            int j;

            if (!tile)
                goto done;
            for (j = 0; j < 4; j++) {
                s[j] = r->screen[st.first + q[j]];
                p[j] = &r->view[st.first + q[j]];
            }
            if (is_far) {
                if (far_visible(s, q[4]) && p[0]->z > 0 && p[1]->z > 0 && p[2]->z > 0 && p[3]->z > 0)
                    g_road_paint.whole(quad_texture(&st, q, tile), s);
            } else {
                if (near_visible_back(p, s, q[4], near_z)) {
                    unsigned char *shape = quad_texture(&st, q, tile);
                    if (shape) {
                        raster_tex t;
                        shape_tex(shape, &t);
                        quad_view_back(&t, rd32(tile), 0, rd32(tile + 4), 0, p, s, near_z);
                    }
                }
            }
            if (q[10]) {
                walls(&st, tile);
                for (c = 0; c < q[10]; c++) {
                    while (xrem > 0 && r->xnode == st.row_node)
                        draw_object_fwd(st.row < 0 ? 0 : st.row, 1, &xrem);
                    cars_behind(st.row_node);
                    st.row_node = (int)((unsigned)(st.row_node + 1) & g_track.node_mask);
                }
                st.row -= q[10];
                if (!is_far)
                    st.variant = near_variant(st.row);
            }
        }
    }
    if (include_base)
        cars_behind((node + 1) & (int)g_track.node_mask);
done:
    g_road_cur = &g_road;
    g_road_back_wall = 0;
}

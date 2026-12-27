/* The main menu, "Control Central" (fe_main_menu 0x42c30, NOTES §4.2): the player's car,
   the opponent, the race type and the location, each a picture with arrows; the buttons
   Race, Options, Chat (network games only) and Cancel. The network game's parts are left
   out (Danik, 2026-10-18). */
#include "mainmenu.h"
#include "config.h"
#include "credits.h"
#include "fe.h"
#include "files.h"
#include "font.h"
#include "fsh.h"
#include "menu.h"
#include "options.h"
#include "race.h"
#include "session.h"
#include "showcase.h"
#include "trackrec.h"
#include "sound.h"
#include "video.h"
#include <stdio.h>
#include <string.h>

/* 1995 Control Central selections (TNFS.EXE 0x11b4a..0x14e00) */
enum { R_AND_T, OPPONENT, PLAYER, LOCATION, OPTIONS, DRIVE, NOTHING };

/* the pointer is put on the one chosen by the keys (TNFS.EXE 0x100e8, 0x100f8) */
static const int sel_x[7] = { 135, 479, 175, 442, 190, 168, 320 };
static const int sel_y[7] = { 27, 141, 239, 317, 364, 404, 240 };

/* 1995 CONTROL QFS picture names (7 tracks: city, coast, alpine, loop1..3, loopx) */
static const char *const track_pic[3][10] = {
    { "city", "coast", "alpine", "loop1", "loop2", "loop3", "loopx", "loopx", "loopx", "loopx" },
    { "city", "coast", "alpine", "loop1", "loop2", "loop3", "loopx", "loopx", "loopx", "loopx" },
    { "city", "coast", "alpine", "loop1", "loop2", "loop3", "loopx", "loopx", "loopx", "loopx" },
};
static const char *const player_pic[12] = { "rx71", "nsx1", "sup1", "9111", "vet1", "vip1",
                                            "5121", "dia1", "war1", "war1", "war1", "war1" };
static const char *const opponent_pic[12] = { "rx72", "nsx2", "sup2", "9112", "vet2", "vip2",
                                              "5122", "dia2", "slew", "watch2", "tourny", "war2" };
/* 1995 race type banners stored inside CENTRAL.QFS (TNFS.EXE 0x1004c) */
static const char *const race_type_shape[4] = { "time", "head", "sing", "tour" };
/* the tournament's car for each track (TNFS.EXE 0x10108) */
static const int tournament_car[7] = { 0, 3, 6, 0, 3, 6, 7 };

/* What stays from one visit to the next, and what the typed codes unlock */
int g_mirror, g_rally;                  /* 0x12dd28, 0x12dd2c: the track's versions */
int g_mirror_ok, g_rally_ok;            /* 0xec454, 0xec458 */
int g_vegas_ok;                         /* 0xec460 (track 6 offered) */
static int g_vegas_typed;               /* 0xec464 */
int g_warrior_ok;                       /* 0xf7494 */
static int g_no_mercy;                  /* 0xf7492: End held on head to head */
static int g_explode, g_nitro;          /* 0xf74a4, 0x12cca0 (the race's, g_race_codes) */
static int g_letter;                    /* 0x12ccaa: a letter held */
static int g_code_at[8];                /* 0xec4d8..: how far each code is typed */

static fsh_file g_art;                  /* control/central.qfs (0xec518) */
static struct {
    fsh_file f;
    int loaded, tried, key[3];
} g_pic[3];                             /* track, player, opponent */
enum { PIC_TRACK, PIC_PLAYER, PIC_OPPONENT };

static int cw(int at) { return config_word(at); }
static void cset(int at, int v) { config_set_word(at, v); }

static void art(const char *name, int see_through)
{
    shape s;
    if (fsh_find(&g_art, name, &s))
        fe_draw_shape(&s, see_through);
}

static void art_at(const char *name, int x, int y, int see_through)
{
    shape s;
    if (fsh_find(&g_art, name, &s)) {
        s.x = x;
        s.y = y;
        fe_draw_shape(&s, see_through);
    }
}

/* a picture of its own file (0x83f18), its shape "0000", loaded again only when what it
   shows changes */
static void picture(int which, const char *name, int k0, int k1, int k2)
{
    shape s;
    if (!g_pic[which].tried || g_pic[which].key[0] != k0 || g_pic[which].key[1] != k1 ||
        g_pic[which].key[2] != k2) {
        char path[256];
        if (g_pic[which].loaded)
            fsh_free(&g_pic[which].f);
        snprintf(path, sizeof path, "%s/CONTROL/%s.QFS", art_dir(), name);
        g_pic[which].loaded = fsh_load(&g_pic[which].f, path);
        g_pic[which].tried = 1;
        if (!g_pic[which].loaded)
            fprintf(stderr, "renfs: %s is missing\n", path);
        g_pic[which].key[0] = k0;
        g_pic[which].key[1] = k1;
        g_pic[which].key[2] = k2;
    }
    if (g_pic[which].loaded && fsh_find(&g_pic[which].f, "0000", &s))
        fe_draw_shape(&s, 0);
}

/* the showcase from a car's picture (0x45189, 0x4545c; not with the Warrior): the menu's
   music faded out, the showcase's. The opponent's car is shown as the player's for its
   time (the traffic's as the RX-7), and the car it ends on is the opponent's after */
static void showcase(int opponent)
{
    int car = cw(CFG_CAR), opp = cw(CFG_OPPONENT);

    music_fade_out();
    pal_fade_down(0, 256);
    music_wait_end();
    music_start("showcase.asf");
    if (g_pic[PIC_OPPONENT].loaded) {      /* (0xec4fc = 0x14: loaded again) */
        fsh_free(&g_pic[PIC_OPPONENT].f);
        g_pic[PIC_OPPONENT].loaded = 0;
    }
    g_pic[PIC_OPPONENT].tried = 0;
    if (opponent)
        cset(CFG_CAR, opp == 8 ? 0 : opp);
    fe_showcase();
    music_random();                        /* 0x63e2c */
    if (opponent) {
        cset(CFG_OPPONENT, cw(CFG_CAR));
        cset(CFG_CAR, car);
    }
}

/* the track's screen from its picture (0x456af; not over a link): the menu's music
   faded out, the showcase's */
static void track_screen(void)
{
    music_fade_out();
    pal_fade_down(0, 256);
    music_wait_end();
    music_start("showcase.asf");
    if (g_pic[PIC_OPPONENT].loaded) {      /* (0xec4fc = 0x14: loaded again) */
        fsh_free(&g_pic[PIC_OPPONENT].f);
        g_pic[PIC_OPPONENT].loaded = 0;
    }
    g_pic[PIC_OPPONENT].tried = 0;
    fe_track_screen();
    music_random();                        /* 0x63e2c */
}

/* 0x424c0: the pictures let go */
static void pictures_free(void)
{
    for (int i = 0; i < 3; i++) {
        if (g_pic[i].loaded) {
            fsh_free(&g_pic[i].f);
            g_pic[i].loaded = 0;
        }
        g_pic[i].tried = 0;
    }
    fsh_free(&g_art);
}

/* car_setup 0x73a80: ABS and traction control as the player's car has them */
void fe_car_setup(void)
{
    static const int a[12] = { 1, 1, 1, 1, 1, 0, 1, 0, 0, 0, 0, 0 };
    static const int b[12] = { 0, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0 };
    int car = cw(CFG_CAR);
    if (car < 0 || car > 11)
        car = 0;
    cset(CFG_ABS, a[car] ? 0 : 2);         /* on, or none on that car */
    cset(CFG_TCS, b[car] ? 1 : 2);         /* off, or none */
}

/* the laps from the race length; the open roads (3-6 are circuits in 1995) run half as long */
static void set_laps(void)
{
    int track = cw(CFG_TRACK), circuit = track >= 3 && track <= 6;
    int len = cw(CFG_RACE_LENGTH);
    cset(CFG_LAPS, len == 0 ? (circuit ? 2 : 4) : len == 1 ? (circuit ? 6 : 8) : (circuit ? 12 : 16));
}

/* 0x425b0: a new race type sets the opponent */
static void race_type_changed(void)
{
    int opp = cw(CFG_OPPONENT);
    int unlocked = g_vegas_typed || cw(CFG_UNLOCKED);
    switch (cw(CFG_RACE_TYPE)) {
    case 0:                                /* time trial: the clock */
        g_no_mercy = 0;
        g_vegas_ok = unlocked;
        cset(CFG_OPPONENT, 9);
        break;
    case 1:                                /* head to head: a car, the player's if none */
        g_vegas_ok = unlocked;
        if (opp >= 8 && opp <= 10)
            cset(CFG_OPPONENT, cw(CFG_CAR));
        break;
    case 2:                                /* single race: traffic */
        g_vegas_ok = unlocked;
        g_no_mercy = 0;
        cset(CFG_OPPONENT, 8);
        break;
    case 3: {                              /* tournament: its car class by track */
        int track;
        g_no_mercy = 0;
        g_mirror = g_rally = 0;
        if (!cw(CFG_UNLOCKED))
            g_vegas_ok = 0;
        if ((!g_vegas_ok && cw(CFG_TRACK) == 6) || cw(CFG_TRACK) >= 7)
            cset(CFG_TRACK, 0);
        track = cw(CFG_TRACK);
        cset(CFG_CAR, tournament_car[track < 0 || track > 6 ? 0 : track]);
        fe_car_setup();
        cset(CFG_OPPONENT, 10);
        cset(CFG_RACE_LENGTH, 1);
        cset(CFG_LAPS, track < 3 || track > 6 ? 8 : 6);
        break;
    }
    }
}

/* 0x4287c: the next track; its mirrored and rally versions first when unlocked */
static void track_next(void)
{
    int type3 = cw(CFG_RACE_TYPE) == 3;
    if (!g_mirror) {
        if (!g_rally) {
            if (g_mirror_ok && !type3) {
                g_mirror = 1;
                return;
            }
            if (g_rally_ok && !type3) {
                g_rally = 1;
                return;
            }
        } else
            g_rally = 0;
    } else {
        g_mirror = 0;
        if (g_rally_ok && !type3) {
            g_rally = 1;
            return;
        }
    }
    /* 1995: 7 tracks (0..5, Lost Vegas 6 when offered) */
    if (cw(CFG_TRACK) >= (g_vegas_ok ? 7 : 6))
        cset(CFG_TRACK, 0);
    else
        cset(CFG_TRACK, (cw(CFG_TRACK) + 1) % (g_vegas_ok ? 7 : 6));
}

/* 0x42984: the track before (the same versions, the other way) */
static void track_previous(void)
{
    int type3 = cw(CFG_RACE_TYPE) == 3, track;
    if (g_rally) {
        g_rally = 0;
        if (!g_mirror_ok)
            return;
        g_mirror = 1;
        return;
    }
    if (g_mirror) {
        g_mirror = 0;
        return;
    }
    track = cw(CFG_TRACK);
    track = track >= (g_vegas_ok ? 7 : 6) ? (g_vegas_ok ? 6 : 5) : track - 1;
    if (track < 0)
        track = g_vegas_ok ? 6 : 5;
    cset(CFG_TRACK, track);
    if (g_rally_ok && !type3) {
        g_rally = 1;
        return;
    }
    if (g_mirror_ok && !type3)
        g_mirror = 1;
}

/* the player's car: in a tournament within its class (by the track: 0-2, 3-5, 6-7);
   the Warrior after 7 once unlocked */
static void car_step(int right)
{
    int car = cw(CFG_CAR), track = cw(CFG_TRACK);
    if (cw(CFG_RACE_TYPE) == 3) {
        int lo = track == 0 || track == 3 ? 0 : track == 1 || track == 4 ? 3 : 6;
        int hi = lo == 0 ? 2 : lo == 3 ? 5 : 7;
        car = car == 11 ? (right ? 0 : 7) : car + (right ? 1 : -1);
        if (right && car > hi)
            car = lo;
        if (!right && car < lo)
            car = hi;
    } else if (right) {
        car = g_warrior_ok && car == 7 ? 11 : car == 11 ? 0 : car + 1 > 7 ? 0 : car + 1;
    } else {
        car = car == 11 ? 7 : car - 1;
        if (car < 0)
            car = g_warrior_ok ? 11 : 7;
    }
    cset(CFG_CAR, car);
    fe_car_setup();
}

/* the opponent: the cars, and in a single race traffic (8) too */
static void opponent_step(int right)
{
    int opp = cw(CFG_OPPONENT), last = cw(CFG_RACE_TYPE) == 2 ? 8 : 7;
    if (right)
        opp = opp == 11 || opp + 1 > last ? 0 : opp + 1;
    else {
        opp = opp == 11 ? last : opp - 1;
        if (opp < 0)
            opp = last;
    }
    cset(CFG_OPPONENT, opp);
}

/* 0x91d60 for the letters: their PC scan codes */
static int letter_scan(int c)
{
    static const char rows[] = "QWERTYUIOP\0\0\0\0ASDFGHJKL\0\0\0\0\0ZXCVBNM";
    const char *p = memchr(rows, c, sizeof rows - 1);
    return p ? 0x10 + (int)(p - rows) : 0;
}

/* the first letter held, 'A'..'Z', or 0 */
static int letter_held(void)
{
    for (int c = 'A'; c <= 'Z'; c++)
        if (key_down(letter_scan(c)))
            return c;
    return 0;
}

/* 0x46e94: one more letter of a code; 1 when it is complete */
static int code_typed(int n, const char *code, int letter)
{
    /* left at the end once complete: the next letter only brings it back to the start */
    if (letter == code[g_code_at[n]]) {
        if (!code[++g_code_at[n]])
            return 1;
    } else
        g_code_at[n] = 0;
    return 0;
}

/* the codes typed on this screen (stored as letter + 99 at 0xec48c..) */
static int codes(void)
{
    int letter = letter_held(), redraw = 0, type3 = cw(CFG_RACE_TYPE) == 3;
    if (g_letter) {                        /* one letter at a time: until let go */
        g_letter = letter;
        return 0;
    }
    if (!letter)
        return 0;
    g_letter = 1;
    if (!g_mirror_ok && code_typed(0, "SKCART", letter)) {        /* tracks mirrored */
        g_mirror_ok = 1;
        fe_play_sound(0x48);
        if (!type3) {
            g_mirror = 1;
            g_rally = 0;
            redraw = 1;
        }
    }
    if (!g_rally_ok && code_typed(1, "EARALLYE", letter)) {       /* rally tracks */
        g_rally_ok = 1;
        fe_play_sound(0x48);
        if (!type3) {
            g_rally = 1;
            g_mirror = 0;
            redraw = 1;
        }
    }
    if (!g_explode && !type3 && code_typed(2, "EXPLODE", letter)) {
        g_explode = 1;
        fe_play_sound(0x48);
    }
    if (!g_nitro && !type3 && code_typed(6, "NITRO", letter)) {
        g_nitro = 1;
        fe_play_sound(0x48);
    }
    if (!g_vegas_typed && !type3 && code_typed(3, "CASINOVILLE", letter))
        g_vegas_typed = g_vegas_ok = 1;    /* Lost Vegas (no sound) */
    if (!type3 && code_typed(4, "CONCEPTCAR", letter)) {          /* the Warrior */
        g_warrior_ok = 1;
        redraw = 1;
        cset(CFG_CAR, 11);
        fe_play_sound(0x48);
    }
    if (!type3 && code_typed(5, "TURBO", letter)) {
        g_cheat_flags |= 0x08;
        fe_play_sound(0x48);
    }
    if (!type3 && code_typed(7, "ROCKYROAD", letter)) {          /* all of it, kept */
        int level = (cw(CFG_UNLOCKED) == 1) + 1;
        cset(CFG_UNLOCKED, level);
        if (!g_vegas_ok)
            g_vegas_ok = level;
        g_warrior_ok = g_mirror_ok = 1;
        if (level > 1)
            g_rally_ok = 1;
    }
    return redraw;
}

static int in_rect(int x0, int x1, int y0, int y1)
{
    int x, y;
    mouse_read(&x, &y);
    return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}

static void place_mouse(int sel)
{
    mouse_place(sel_x[sel], sel_y[sel]);   /* 0x71ad4: placed and remembered */
    fe_mouse_save();
}

/* 1995 Road & Track dropdown menu (CONTROL/R_TMENU.QFS, TNFS.EXE 0x111f0..0x11b49):
   returns 0 to return to Control Central, 1 to exit to system, 2 after credits */
static int r_tmenu(void)
{
    static const char *const lit[3] = { "viel", "retl", "exil" };
    static const char *const dark[3] = { "vied", "retd", "exid" };
    static const int px[3] = { 160, 160, 460 };
    static const int py[3] = { 16, 42, 16 };
    fsh_file f;
    shape sh;
    char path[256];
    int sel = 0, redraw = 1, done = 0, result = 0;
    int ready = 0, released = 0, k;
    unsigned held = 0;

    snprintf(path, sizeof path, "%s/CONTROL/R_TMENU.QFS", art_dir());
    if (!fsh_load(&f, path)) {
        fprintf(stderr, "renfs: %s is missing\n", path);
        return 0;
    }
    mouse_place(px[sel], py[sel]);
    fe_mouse_save();

    while (!done && !g_quit) {
        int over = -1;
        if (in_rect(0x2d, 0x118, 0, 0x19))
            over = 0;
        else if (in_rect(0x2d, 0x118, 0x1b, 0x34))
            over = 1;
        else if (in_rect(0x131, 0x258, 0, 0x19))
            over = 2;
        if (over >= 0 && over != sel) {
            sel = over;
            fe_play_sound(0x47);
            redraw = 1;
        }
        if (redraw) {
            if (fsh_find(&f, "bgnd", &sh))
                fe_draw_shape(&sh, 0);
            for (int i = 0; i < 3; i++)
                if (fsh_find(&f, i == sel ? lit[i] : dark[i], &sh))
                    fe_draw_shape(&sh, 0);
            mouse_show(1);
            g_mouse_active = 1;
            redraw = 0;
        }
        k = fe_read_keys();
        if (!ready && k != 0x1b && k != 0x20 && k != 0x0d) {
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
            int clicked_below = g_mouse_buttons == 1 && released && in_rect(0, 0x280, 0x37, 0x1e0);
            fe_mouse_press();
            if (ready || clicked_below) {
                fe_play_sound(0x48);
                if (clicked_below || sel == 1) {
                    done = 1;
                    result = 0;
                } else if (sel == 0) {
                    mouse_show(0);
                    pal_fade_down(0, 256);
                    music_fade_out();
                    music_wait_end();
                    music_start("CREDITS.ASF");
                    fe_credits();
                    music_fade_out();
                    music_wait_end();
                    music_random();
                    done = 1;
                    result = 2;
                } else if (sel == 2) {
                    if (fe_yes_no_dialog(g_german ? "Zuruck zum system ?" : "Exit to system ?")) {
                        done = 1;
                        result = 1;
                    } else
                        redraw = 1;
                }
            }
            released = ready = 0;
            held = 0;
            ticksince();
        } else if (k && ready) {
            if (k == 0x1b) {
                fe_play_sound(0x48);
                done = 1;
                result = 0;
            } else if (k == 0x4800 || k == 0x5000) {
                fe_mouse_hide();
                sel = sel == 0 ? 1 : 0;
                mouse_place(px[sel], py[sel]);
                fe_mouse_save();
                fe_play_sound(0x47);
                redraw = 1;
            } else if (k == 0x4b00 || k == 0x4d00) {
                fe_mouse_hide();
                sel = sel == 2 ? 0 : 2;
                mouse_place(px[sel], py[sel]);
                fe_mouse_save();
                fe_play_sound(0x47);
                redraw = 1;
            }
            ready = 0;
            held = 0;
            ticksince();
        } else if (!k)
            ready = 1;

        video_retrace();
    }
    fsh_free(&f);
    return result;
}

/* the screen drawn again (1995 TNFS.EXE 0x12295..0x1291a) */
static void draw(int sel, int arrow)
{
    int track = cw(CFG_TRACK), car = cw(CFG_CAR), opp = cw(CFG_OPPONENT), type = cw(CFG_RACE_TYPE);
    int version = g_mirror ? 1 : g_rally ? 2 : 0;
    const char *opp_name;

    art("bgnd", 0);
    if (track >= 0 && track < 7) {
        picture(PIC_TRACK, track_pic[version][track], track, g_mirror, g_rally);
        art(track > 2 ? "trak" : "road", 0);
        if (type == 3 && g_session.raced[track])
            art("flag", 1);                /* tournament track raced (0x123a9) */
    }
    if (car >= 0 && car < 12)
        picture(PIC_PLAYER, player_pic[car], car, 0, 0);
    opp_name = opp >= 0 && opp < 12 ? opponent_pic[opp] : "slew";
    if (type == 3)                         /* the tournament's class */
        opp_name = car < 3 ? "tourny3" : car < 6 ? "tourny2" : "tourny1";
    picture(PIC_OPPONENT, opp_name, opp, type == 3 ? car : -1, 0);
    art(g_no_mercy ? "merc" : race_type_shape[type < 0 || type > 3 ? 0 : type], 0);
    art(type == 0 ? "timo" : type == 2 ? "cpsd" : "cpud", 0);
    switch (sel) {
    case R_AND_T:
        art("r&tl", 0);
        break;
    case OPPONENT:
        art("baro", 1);
        if (arrow == 1)
            art_at("arrl", 0x159, 0x84, 1);
        else if (arrow == 2)
            art_at("arrr", 0x262, 0x84, 1);
        break;
    case PLAYER:
        art("barp", 1);
        if (arrow == 1)
            art_at("arrl", 0x19, 0xeb, 1);
        else if (arrow == 2)
            art_at("arrr", 0x13b, 0xeb, 1);
        break;
    case LOCATION:
        art("barr", 1);
        if (arrow == 1)
            art_at("arrl", 0x159, 0x134, 1);
        else if (arrow == 2)
            art_at("arrr", 0x216, 0x134, 1);
        break;
    case OPTIONS:
        art("optl", 0);
        break;
    case DRIVE:
        art("dril", 0);
        break;
    }
}

int fe_main_menu(void)
{
    unsigned char pal[768];
    shape pal_shape;
    int sel = PLAYER, arrow = 0, redraw = 1, first = 1, changed = 0, done = 0, result = 0;
    int ready = 1, released = 1, prev_track = -1, prev_type = -1, k;
    unsigned held = 0;
    char path[256];

    place_mouse(PLAYER);
    /* the codes' unlocks kept in CONFIG.DAT; the Warrior is not kept as the car */
    g_vegas_ok = cw(CFG_UNLOCKED);
    g_vegas_typed = 0;
    g_mirror_ok = g_mirror = g_rally = 0;
    g_rally_ok = 0;
    if (cw(CFG_UNLOCKED) >= 1)
        g_warrior_ok = g_mirror_ok = 1;
    if (cw(CFG_UNLOCKED) >= 2)
        g_rally_ok = 1;
    if ((!g_vegas_ok && cw(CFG_TRACK) == 6) || cw(CFG_TRACK) >= 7)
        cset(CFG_TRACK, 0);
    if (cw(CFG_CAR) == 11)
        cset(CFG_CAR, 0);

    snprintf(path, sizeof path, "%s/CONTROL/CENTRAL.QFS", art_dir());
    if (!fsh_load(&g_art, path) || !fsh_find(&g_art, "!pal", &pal_shape) ||
        !fsh_palette(&g_art, 0, pal)) {
        fprintf(stderr, "renfs: %s is missing\n", path);
        return 0;
    }
    fe_sound_bank_load();
    fe_mouse_load();
    fe_mouse_save();

    while (!done) {
        /* the mouse over a panel, an arrow or a button picks it (1995 TNFS.EXE 0x11e5e..0x1228a) */
        int over = NOTHING, over_arrow = 0;
        int type = cw(CFG_RACE_TYPE);
        if (in_rect(0, 0x114, 0, 0x3c))
            over = R_AND_T;
        else if (in_rect(0x153, 0x271, 0x53, 0xca) && (type == 1 || type == 2)) {
            over = OPPONENT;
            over_arrow = in_rect(0x155, 0x16a, 0x81, 0x9d) ? 1 : in_rect(0x25d, 0x26f, 0x81, 0x9d) ? 2 : 0;
        } else if (in_rect(0x13, 0x14a, 0xa2, 0x14a)) {
            over = PLAYER;
            over_arrow = in_rect(0x15, 0x28, 0xe8, 0x104) ? 1 : in_rect(0x136, 0x148, 0xe8, 0x104) ? 2 : 0;
        } else if (in_rect(0x153, 0x225, 0xfe, 0x17f)) {
            over = LOCATION;
            over_arrow = in_rect(0x155, 0x168, 0x131, 0x14e) ? 1 : in_rect(0x20f, 0x223, 0x131, 0x14e) ? 2 : 0;
        } else if (in_rect(0x5f, 0x122, 0x15b, 0x181))
            over = OPTIONS;
        else if (in_rect(0x5f, 0x122, 0x183, 0x1a7))
            over = DRIVE;
        if (over != sel) {
            sel = over;
            changed = 1;
        }
        if ((sel == OPPONENT || sel == PLAYER || sel == LOCATION) && over_arrow != arrow) {
            arrow = over_arrow;
            changed = 1;
        } else if (sel != OPPONENT && sel != PLAYER && sel != LOCATION && arrow) {
            arrow = 0;
            changed = 1;
        }

        if (prev_track != cw(CFG_TRACK)) {  /* a new track: its laps */
            prev_track = cw(CFG_TRACK);
            changed = 1;
            if (cw(CFG_RACE_TYPE) == 3) {
                int t = cw(CFG_TRACK);
                cset(CFG_CAR, tournament_car[t < 0 || t > 6 ? 0 : t]);
                fe_car_setup();
            }
            set_laps();
        }
        if (prev_type != cw(CFG_RACE_TYPE)) {
            race_type_changed();
            prev_type = cw(CFG_RACE_TYPE);
            changed = 1;
        }

        if (redraw) {
            redraw = 0;
            draw(sel, arrow);
            mouse_show(1);                 /* 0x52288 */
            g_mouse_active = 1;
            if (first) {
                redraw = 1;                /* once more */
                if (g_mouse_active)
                    fe_mouse_read();
                pal_fade_up(pal, 0, 256);
                inv_build();               /* 0x8227c again */
                fe_styles_init();
                first = 0;
                settimeout(12000);         /* 2 minutes */
            }
        }
        if (changed) {                     /* (the buttons drawn here are drawn over by the
                                              redraw before they are seen) */
            if (sel != NOTHING)
                fe_play_sound(0x47);
            redraw = 1;
            changed = 0;
        }

        k = fe_read_keys();
        if (!ready && k != 0x1b && k != 0x20 && k != 0x0d) {
            held += ticksince();
            if (held > 25)
                ready = 1;
        }
        if (codes())
            redraw = 1;
        if (cw(CFG_RACE_TYPE) == 1 && key_down(0x4f)) {   /* End held: "No mercy" */
            if (!g_no_mercy) {
                g_no_mercy = 1;
                g_cheat_flags |= 0x04;
                redraw = 1;
            }
        } else if (g_no_mercy) {
            g_no_mercy = 0;
            g_cheat_flags &= ~0x04;
            redraw = 1;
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
                case R_AND_T: {
                    int r = r_tmenu();
                    if (r == 1) {
                        fe_flush_keys();
                        done = 1;
                        result = 0;
                    } else if (r == 2) {
                        place_mouse(sel);
                        redraw = first = 1;
                    } else {
                        place_mouse(sel);
                        redraw = 1;
                    }
                    break;
                }
                case OPPONENT:
                    if (in_rect(0x25d, 0x270, 0x81, 0x9d))
                        opponent_step(1), redraw = 1;
                    else if (in_rect(0x155, 0x16a, 0x81, 0x9d))
                        opponent_step(0), redraw = 1;
                    else if (cw(CFG_CAR) != 11) {
                        showcase(1);
                        place_mouse(sel);
                        redraw = first = 1;
                    }
                    break;
                case PLAYER:
                    if (in_rect(0x136, 0x149, 0xe8, 0x104))
                        car_step(1), redraw = 1;
                    else if (in_rect(0x15, 0x28, 0xe8, 0x104))
                        car_step(0), redraw = 1;
                    else if (cw(CFG_CAR) != 11) {
                        showcase(0);
                        place_mouse(sel);
                        redraw = first = 1;
                    }
                    break;
                case LOCATION:
                    if (in_rect(0x20f, 0x224, 0x131, 0x14e))
                        track_next(), redraw = 1;
                    else if (in_rect(0x155, 0x168, 0x131, 0x14e))
                        track_previous(), redraw = 1;
                    else if (cw(CFG_TRACK) != 9) {
                        track_screen();
                        place_mouse(sel);
                        redraw = first = 1;
                    }
                    break;
                case DRIVE:
                    if (cw(CFG_RACE_TYPE) == 3 && g_session.raced[cw(CFG_TRACK) % 7]) {
                        /* a tournament's track raced already (0x45a32) */
                        fe_message_box(g_german ? "Strecke bereits fertiggestellt"
                                                : "Track already completed");
                        settimeout(100);
                        while (!timedout() && !g_quit) {
                            video_retrace();
                            if (g_mouse_active)
                                fe_mouse_read();
                        }
                        settimeout(12000);
                        redraw = 1;
                        break;
                    }
                    g_game_on = 1;         /* (0x45ab7) */
                    if (cw(CFG_RACE_TYPE) == 3) {
                        /* (the codes not taken into a tournament) */
                        g_explode = 0;
                        g_rally = 0;
                        g_cheat_flags &= ~8ul;
                        g_warrior_ok = 0;
                    }
                    mouse_show(0);
                    pictures_free();
                    music_fade_out();
                    fe_sound_bank_free();
                    pal_fade_down(0, 256);
                    music_wait_end();
                    fe_sound_unmute();     /* (0x45b21: F5's silence ends) */
                    g_race_codes.mirror = g_mirror;
                    g_race_codes.rally = g_rally;
                    g_race_codes.nitro = g_nitro;
                    g_race_codes.explode = g_explode;
                    race_from_menu();
                    /* back: "No mercy" over, the menu loaded and faded in again */
                    g_no_mercy = 0;
                    g_cheat_flags &= ~4ul;
                    if (g_quit || !fsh_load(&g_art, path) || !fsh_palette(&g_art, 0, pal)) {
                        done = 1;
                        result = 1;
                        break;
                    }
                    fe_sound_bank_load();
                    fe_mouse_load();
                    place_mouse(sel);
                    fe_mouse_save();
                    redraw = first = 1;
                    break;
                case OPTIONS:              /* back with everything loaded and faded in
                                              again (0x4577a) */
                    pal_fade_down(0, 256);
                    pictures_free();
                    fe_options_screen();
                    if (!fsh_load(&g_art, path) || !fsh_palette(&g_art, 0, pal)) {
                        done = 1;
                        break;
                    }
                    place_mouse(sel);
                    redraw = first = 1;
                    break;
                }
            }
            released = ready = 0;
            ticksince();
            held = 0;
        } else if (k && ready) {
            int left = k == 0x4b00, right = k == 0x4d00;
            if (k == 0x1b) {
                fe_play_sound(0x48);
                if (fe_yes_no_dialog(g_german ? "Zuruck zum system ?" : "Exit to system ?")) {
                    fe_flush_keys();
                    done = 1;
                    result = 0;
                } else
                    redraw = 1;
            } else if (k == 0x4800 || k == 0x5000) {
                int t = cw(CFG_RACE_TYPE), opp_off = t == 0 || t == 3;
                fe_mouse_hide();
                if (sel == NOTHING)
                    sel = PLAYER;
                else if (k == 0x4800) {
                    sel = (sel + 5) % 6;
                    if (sel == OPPONENT && opp_off)
                        sel = R_AND_T;
                } else {
                    sel = (sel + 1) % 6;
                    if (sel == OPPONENT && opp_off)
                        sel = PLAYER;
                }
                changed = 1;
                place_mouse(sel);
            } else if (left || right) {
                fe_mouse_hide();
                switch (sel) {
                case OPPONENT:
                    fe_play_sound(0x48);
                    opponent_step(right);
                    redraw = 1;
                    place_mouse(sel);
                    break;
                case PLAYER:
                    fe_play_sound(0x48);
                    car_step(right);
                    redraw = 1;
                    place_mouse(sel);
                    break;
                case LOCATION:
                    fe_play_sound(0x48);
                    if (right)
                        track_next();
                    else
                        track_previous();
                    redraw = 1;           /* the laps, and a tournament's car, follow below */
                    place_mouse(sel);
                    break;
                default:
                    break;
                }
            }
            settimeout(12000);
            ticksince();
            ready = 0;
            held = 0;
        } else if (!k)
            ready = 1;

        video_retrace();
        if (g_quit)
            done = 1, result = 1;
        if (!done && !first) {
            if (timedout() && cw(CFG_RACE_TYPE) != 3) {   /* 2 minutes: back to the title */
                fe_play_sound(0x48);
                done = 1;
                result = 2;
            } else if (g_mouse_buttons == 2 && released) {
                if (fe_yes_no_dialog(g_german ? "Spiel verlassen ?" : "Exit game ?")) {
                    done = 1;
                    result = 0;
                }
                fe_flush_keys();
                do {
                    if (g_mouse_active)
                        fe_mouse_read();
                    video_retrace();
                } while ((fe_read_keys() || g_mouse_buttons) && !g_quit);
            }
        }
    }
    fe_sound_bank_free();
    mouse_show(0);
    pal_fade_down(0, 256);
    pictures_free();
    return result;
}

void fe_unlock(void)
{
    int level = config_word(CFG_UNLOCKED);

    if (!g_vegas_ok)
        g_vegas_ok = level;
    if (level > 0)
        g_warrior_ok = g_mirror_ok = 1;
    if (level > 1)
        g_rally_ok = 1;
}

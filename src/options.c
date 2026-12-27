/* The options screen (fe_options_screen 0x53a30, NOTES §4.2): the gearbox, ABS and
   traction control switched here, and the way to the audio, graphics, controls, load /
   save and credits screens. Done keeps the changes, Cancel and Esc put the three
   switches back. */
#include "options.h"
#include "audioopt.h"
#include "gfxopt.h"
#include "ctrlopt.h"
#include "loadsave.h"
#include "newfeat.h"
#include "config.h"
#include "credits.h"
#include "fe.h"
#include "files.h"
#include "fsh.h"
#include "mainmenu.h"
#include "menu.h"
#include "session.h"
#include "sound.h"
#include "video.h"
#include <stdio.h>
#include <string.h>

/* 1995 OPTIONS.QFS rows, top to bottom, then the two buttons (TNFS.EXE 0x2870e..0x29a39) */
enum { GAME_MODE, SKILL, ABS, TRACTION, AUDIO, GRAPHICS, CONTROLS, MODEM, LOAD_SAVE, NEW_FEATURES, DONE, CANCEL };

/* tightened vertical layout (y0=100, step=31) so all 10 rows including New features fit cleanly above Done/Cancel */
#define OPT_Y0   100
#define OPT_STEP 31

/* the mouse put on a row by the keys */
static const int row_x[12] = { 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 44, 577 };
static const int row_y[12] = { 111, 142, 173, 204, 235, 266, 297, 328, 359, 390, 456, 456 };

static fsh_file g_art;
static unsigned char g_clean_bg[640 * 480];

static void art(const char *name)
{
    shape s;
    if (fsh_find(&g_art, name, &s))
        fe_draw_shape(&s, 0);
}

static void draw_dimmed(const char *s, int x, int y)
{
    text_style saved = g_text;
    text_colour(nearest_colour(0x000000));
    text_draw(&g_fe_font, s, x + 2, y + 2);
    text_colour(nearest_colour(0x786858));
    text_draw(&g_fe_font, s, x, y);
    g_text = saved;
}

/* clean bgnd, tightened rows (Modem dimmed), the four right-aligned values, and Done/Cancel highlight */
static void draw(int sel)
{
    static const char *const labels_en[10] = {
        "Game mode", "Transmission", "ABS", "Traction control", "Audio",
        "Graphics detail", "Controls setup", "Modem setup", "Load and save", "New features"
    };
    static const char *const labels_de[10] = {
        "Spielmodus", "Getriebe", "ABS", "Traktionskontrolle", "Audio",
        "Grafikdetails", "Steuerung", "Modem", "Laden und speichern", "Neue Funktionen"
    };
    static const char *const mode_en[4] = { "Time trial", "Head to head", "Single race", "Tournament" };
    static const char *const mode_de[4] = { "Zeitrennen", "Kopf-an-Kopf", "Einzelrennen", "Turnier" };
    static const char *const skill_en[2] = { "Auto shift", "Manual shift" };
    static const char *const skill_de[2] = { "Automatik", "Handschaltung" };
    static const char *const toggle_en[3] = { "On", "Off", "N/A" };
    static const char *const toggle_de[3] = { "Ein", "Aus", "N/A" };
    const char *const *labels = g_german ? labels_de : labels_en;
    const char *const *mode_v = g_german ? mode_de : mode_en;
    const char *const *skill_v = g_german ? skill_de : skill_en;
    const char *const *toggle_v = g_german ? toggle_de : toggle_en;
    int rt = config_word(CFG_RACE_TYPE);
    int g = config_word(CFG_TRANSMISSION), a = config_word(CFG_ABS), t = config_word(CFG_TCS);
    const char *vals[4];

    vals[0] = mode_v[rt >= 0 && rt <= 3 ? rt : 0];
    vals[1] = skill_v[g & 1];
    vals[2] = toggle_v[a >= 0 && a <= 2 ? a : 2];
    vals[3] = toggle_v[t >= 0 && t <= 2 ? t : 2];

    for (int y = 0; y < 480 && y < g_fb_h; y++)
        memcpy(g_fb + y * g_fb_w, g_clean_bg + y * 640, 640);

    for (int i = 0; i < 10; i++) {
        int y = OPT_Y0 + i * OPT_STEP;
        if (i == MODEM) {
            draw_dimmed(labels[i], 6, y);
        } else {
            fe_style(sel == i ? 1 : 0);
            fe_text(labels[i], 6, y);
            if (i < 4)
                fe_text(vals[i], 503 - text_width(&g_fe_font, vals[i]), y);
        }
    }
    if (sel == DONE)
        art("donl");
    if (sel == CANCEL)
        art("canl");
}

/* leaving by Done or the clock: a loaded game or changed race type fits the opponent */
static void fit_opponent(void)
{
    static const int tournament_car[7] = { 0, 3, 6, 0, 3, 6, 7 };
    int type = config_word(CFG_RACE_TYPE), track = config_word(CFG_TRACK);
    if (type == 3) {
        if (track < 0 || track > 6) {
            track = 0;
            config_set_word(CFG_TRACK, 0);
        }
        config_set_word(CFG_CAR, tournament_car[track]);
        fe_car_setup();
        config_set_word(CFG_OPPONENT, 10);
        config_set_word(CFG_RACE_LENGTH, 1);
        config_set_word(CFG_LAPS, track >= 3 && track <= 6 ? 6 : 8);
    } else if (type == 2)
        config_set_word(CFG_OPPONENT, 8);
    else if (type == 0)
        config_set_word(CFG_OPPONENT, 9);
    else if (config_word(CFG_OPPONENT) > 7)
        config_set_word(CFG_OPPONENT, config_word(CFG_CAR));
}

static void step_game_mode(int right)
{
    if (g_game_on) {
        if (!fe_yes_no_dialog(g_german ? "Wettkampf beenden ?" : "Quit tournament ?"))
            return;
        config_set_word(CFG_RACE_TYPE, 1);
        session_new();
    } else {
        int rt = config_word(CFG_RACE_TYPE);
        config_set_word(CFG_RACE_TYPE, (rt + (right ? 1 : 3)) % 4);
    }
}

static void place(int sel)
{
    mouse_place(row_x[sel], row_y[sel]);   /* 0x71ad4 */
    fe_mouse_save();
}

int fe_options_screen(void)
{
    unsigned char pal[768];
    char path[256];
    /* what Cancel puts back */
    int keep_race_type = config_word(CFG_RACE_TYPE);
    int keep_gearbox = config_word(CFG_TRANSMISSION), keep_auto = config_word(CFG_AUTO);
    int keep_abs = config_word(CFG_ABS), keep_tcs = config_word(CFG_TCS);
    int sel = GAME_MODE, redraw = 1, first = 1, changed = 0, done = 0;
    int ready = 1, released = 1, loaded = 0, k;
    unsigned held = 0;

    place(GAME_MODE);
    snprintf(path, sizeof path, "%s/OPTION/OPTIONS.QFS", art_dir());
    if (!fsh_load(&g_art, path) || !fsh_palette(&g_art, 0, pal)) {
        fprintf(stderr, "renfs: %s is missing\n", path);
        return 0;
    }
    fe_build_clean_bg(g_clean_bg, &g_art, pal, 0, 1);
    fe_styles_init();
    if (g_mouse_active)
        fe_mouse_read();
    fe_mouse_save();

    while (!done) {
        /* mouse Y-bands matching tightened layout (OPT_Y0=100, OPT_STEP=31); Modem row skipped */
        int mx, my, over = -1;
        mouse_read(&mx, &my);
        if (my <= 126)
            over = GAME_MODE;
        else if (my <= 157)
            over = SKILL;
        else if (my <= 188)
            over = ABS;
        else if (my <= 219)
            over = TRACTION;
        else if (my <= 250)
            over = AUDIO;
        else if (my <= 281)
            over = GRAPHICS;
        else if (my <= 312)
            over = CONTROLS;
        else if (my <= 343)
            over = -1;                     /* Modem dimmed/unselectable */
        else if (my <= 374)
            over = LOAD_SAVE;
        else if (my <= 416)
            over = NEW_FEATURES;
        else if (mx <= 0x141 && my <= 0x1e0)
            over = DONE;
        else if (mx >= 0x143 && my <= 0x1df)
            over = CANCEL;
        if (over >= 0 && over != sel) {
            sel = over;
            changed = 1;
        }

        if (redraw) {
            if (first) {
                unsigned char black[768];
                memset(black, 0, sizeof black);
                video_palette(pal, 0, 256);
                inv_build();
                fe_styles_init();
                draw(sel);
                video_palette(black, 0, 256);
                mouse_show(1);                 /* mouse_draw 0x52288 */
                g_mouse_active = 1;
                fe_mouse_save();
                if (g_mouse_active)
                    fe_mouse_read();
                pal_fade_up(pal, 0, 256);
                fe_styles_init();
                first = 0;
            } else {
                draw(sel);
                mouse_show(1);                 /* mouse_draw 0x52288 */
                g_mouse_active = 1;
            }
            settimeout(12000);             /* 2 minutes */
            redraw = changed = 0;
        }
        if (changed) {                     /* the old row dark, the new one lit, then all
                                              of it drawn again (so only the sound shows) */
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
                case GAME_MODE:
                    step_game_mode(1);
                    if (!g_mouse_active)
                        place(sel);
                    redraw = 1;
                    break;
                case SKILL:
                    config_set_word(CFG_TRANSMISSION, config_word(CFG_TRANSMISSION) ^ 1);
                    config_set_word(CFG_AUTO, config_word(CFG_TRANSMISSION) == 0);
                    if (!g_mouse_active)
                        place(sel);
                    changed = 1;
                    break;
                case ABS:                  /* not on a car without it */
                    if (config_word(CFG_ABS) != 2) {
                        config_set_word(CFG_ABS, config_word(CFG_ABS) ^ 1);
                        if (!g_mouse_active)
                            place(sel);
                        changed = 1;
                    }
                    break;
                case TRACTION:
                    if (config_word(CFG_TCS) != 2) {
                        config_set_word(CFG_TCS, config_word(CFG_TCS) ^ 1);
                        if (!g_mouse_active)
                            place(sel);
                        changed = 1;
                    }
                    break;
                case AUDIO:                /* fe_audio_options 0x105dc */
                    pal_fade_down(0, 256);
                    fe_audio_options(AUDIO_OPTIONS);
                    place(sel);
                    first = redraw = 1;
                    break;
                case GRAPHICS:             /* fe_graphics_options 0x32d08 */
                    pal_fade_down(0, 256);
                    fe_graphics_options(GFX_OPTIONS);
                    place(sel);
                    first = redraw = 1;
                    break;
                case CONTROLS:             /* fe_controls_setup 0x22bd0 */
                    pal_fade_down(0, 256);
                    fe_controls_setup(0);
                    place(sel);
                    first = redraw = 1;
                    break;
                case LOAD_SAVE:            /* fe_load_save_screen 0x3c0c8(0) */
                    pal_fade_down(0, 256);
                    fe_load_save(LS_OPTIONS);
                    loaded = 1;
                    place(sel);
                    first = redraw = 1;
                    break;
                case NEW_FEATURES:
                    pal_fade_down(0, 256);
                    fe_new_features(0);
                    place(sel);
                    first = redraw = 1;
                    break;
                case DONE:
                    if (loaded || config_word(CFG_RACE_TYPE) != keep_race_type)
                        fit_opponent();
                    done = 1;
                    break;
                case CANCEL:
                    config_set_word(CFG_RACE_TYPE, keep_race_type);
                    config_set_word(CFG_TRANSMISSION, keep_gearbox);
                    config_set_word(CFG_AUTO, keep_auto);
                    config_set_word(CFG_ABS, keep_abs);
                    config_set_word(CFG_TCS, keep_tcs);
                    music_volume(config_word(CFG_MENU_VOLUME));   /* (0x721ec) */
                    done = 1;
                    break;
                }
            }
            released = ready = 0;
            held = 0;
            ticksince();
        } else if (k && ready) {
            if (k == 0x1b) {               /* as Cancel */
                fe_play_sound(0x48);
                config_set_word(CFG_RACE_TYPE, keep_race_type);
                config_set_word(CFG_TRANSMISSION, keep_gearbox);
                config_set_word(CFG_AUTO, keep_auto);
                config_set_word(CFG_ABS, keep_abs);
                config_set_word(CFG_TCS, keep_tcs);
                music_volume(config_word(CFG_MENU_VOLUME));
                done = 1;
            } else if (k == 0x4800) {      /* up: skip Modem, from buttons to New Features, wrap to Done */
                fe_mouse_hide();
                sel = sel == CANCEL ? NEW_FEATURES : sel == DONE ? NEW_FEATURES : sel - 1;
                if (sel == MODEM)
                    sel = CONTROLS;
                if (sel < 0)
                    sel = DONE;
                changed = 1;
                place(sel);
            } else if (k == 0x5000) {      /* down: skip Modem, from buttons to top */
                fe_mouse_hide();
                sel = sel >= DONE ? GAME_MODE : sel + 1;
                if (sel == MODEM)
                    sel = LOAD_SAVE;
                changed = 1;
                place(sel);
            } else if (k == 0x4b00 || k == 0x4d00) {
                fe_mouse_hide();
                if (sel == GAME_MODE) {
                    fe_play_sound(0x48);
                    step_game_mode(k == 0x4d00);
                    redraw = 1;
                    place(sel);
                } else if (sel == SKILL) {
                    fe_play_sound(0x48);
                    config_set_word(CFG_TRANSMISSION, config_word(CFG_TRANSMISSION) ^ 1);
                    config_set_word(CFG_AUTO, config_word(CFG_TRANSMISSION) == 0);
                    changed = 1;
                    place(sel);
                } else if (sel == ABS) {
                    if (config_word(CFG_ABS) != 2) {
                        fe_play_sound(0x48);
                        config_set_word(CFG_ABS, config_word(CFG_ABS) ^ 1);
                        changed = 1;
                        place(sel);
                    }
                } else if (sel == TRACTION) {
                    if (config_word(CFG_TCS) != 2) {
                        fe_play_sound(0x48);
                        config_set_word(CFG_TCS, config_word(CFG_TCS) ^ 1);
                        changed = 1;
                        place(sel);
                    }
                } else if (sel >= DONE) {  /* left and right: between Done and Cancel */
                    sel = sel == DONE ? CANCEL : DONE;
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
        if (!done && (timedout() || (g_mouse_buttons == 2 && released))) {
            if (loaded || config_word(CFG_RACE_TYPE) != keep_race_type)
                fit_opponent();
            fe_play_sound(0x48);
            done = 1;
        }
    }
    pal_fade_down(0, 256);
    fsh_free(&g_art);
    settimeout(12000);
    return 0;
}

/* race_menu_options 0x12760: the race menus' "Game options" (CHECK/CHKOPTS.QFS), the way
   to the audio, graphics, controls and load / save screens. Cancel and Esc put back what
   those screens changed (CONFIG.DAT +9 .. +0xb4); the settings are saved as it ends */
enum { R_AUDIO, R_GRAPHICS, R_CONTROLS, R_LOAD_SAVE, R_NEW_FEATURES, R_DONE, R_CANCEL };

int race_menu_options(int finish)
{
    static const int rx[7] = { 100, 100, 100, 100, 100, 40, 565 };   /* 0x12700, 0x1270c */
    static const int ry[7] = { 119, 196, 271, 345, 406, 450, 450 };
    static const char *const lit[7] = { "audl", "gral", "conl", "loal", 0, "donl", "canl" };
    unsigned char pal[768], keep[0xac];
    char path[256];
    int sel = R_AUDIO, redraw = 1, first = 1, changed = 0, done = 0;
    int ready = 1, released = 1, k;
    unsigned held = 0;

    memcpy(keep, g_config + 9, sizeof keep);
    mouse_place(rx[sel], ry[sel]);
    snprintf(path, sizeof path, "%s/CHECK/CHKOPTS.QFS", art_dir());
    if (!fsh_load(&g_art, path) || !fsh_palette(&g_art, 0, pal)) {
        fprintf(stderr, "renfs: %s is missing\n", path);
        return 0;
    }
    if (g_mouse_active)
        fe_mouse_read();
    fe_mouse_save();

    while (!done) {
        int mx, my, over = -1;
        mouse_read(&mx, &my);
        if (my <= 0x9b)
            over = R_AUDIO;
        else if (my >= 0x9d && my <= 0xe9)
            over = R_GRAPHICS;
        else if (my >= 0xeb && my <= 0x136)
            over = R_CONTROLS;
        else if (my >= 0x138 && my <= 0x17e)
            over = R_LOAD_SAVE;    /* (not in a network game) */
        else if (my >= 0x180 && my <= 0x1b7)
            over = R_NEW_FEATURES;
        else if (mx <= 0x141 && my >= 0x1b8 && my <= 0x1e0)
            over = R_DONE;
        else if (mx >= 0x143 && my >= 0x1b8 && my <= 0x1df)
            over = R_CANCEL;
        if (over >= 0 && over != sel) {
            sel = over;
            changed = 1;
        }

        if (redraw) {
            if (first) {
                unsigned char black[768];
                memset(black, 0, sizeof black);
                video_palette(pal, 0, 256);
                inv_build();
                fe_styles_init();
                art("bgnd");
                if (lit[sel])
                    art(lit[sel]);
                fe_style(sel == R_NEW_FEATURES ? 1 : 0);
                fe_text("New features", 6, 396);
                video_palette(black, 0, 256);
                mouse_show(1);                 /* mouse_draw 0x52288 */
                g_mouse_active = 1;
                fe_mouse_save();
                if (g_mouse_active)
                    fe_mouse_read();
                pal_fade_up(pal, 0, 256);
                fe_styles_init();
                first = 0;
            } else {
                art("bgnd");
                if (lit[sel])
                    art(lit[sel]);
                fe_style(sel == R_NEW_FEATURES ? 1 : 0);
                fe_text("New features", 6, 396);
                mouse_show(1);                 /* mouse_draw 0x52288 */
                g_mouse_active = 1;
            }
            settimeout(12000);
            redraw = changed = 0;
        }
        if (changed) {                     /* the old row dark, the new one lit */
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
                case R_AUDIO:
                    pal_fade_down(0, 256);
                    fe_audio_options(AUDIO_RACE_MENU);
                    if (!g_mouse_active)
                        mouse_place(rx[sel], ry[sel]);
                    first = redraw = 1;
                    break;
                case R_GRAPHICS:           /* fe_graphics_options 0x32d08(0) */
                    pal_fade_down(0, 256);
                    fe_graphics_options(GFX_RACE_MENU);
                    if (!g_mouse_active)
                        mouse_place(rx[sel], ry[sel]);
                    first = redraw = 1;
                    break;
                case R_CONTROLS:           /* fe_controls_setup 0x22bd0(1) */
                    pal_fade_down(0, 256);
                    fe_controls_setup(1);
                    if (!g_mouse_active)
                        mouse_place(rx[sel], ry[sel]);
                    first = redraw = 1;
                    break;
                case R_LOAD_SAVE:          /* 0x3c0c8(1) at a checkpoint, 0x3d4c4(1) after */
                    pal_fade_down(0, 256);
                    fe_load_save(finish ? LS_FINISH : LS_CHECKPOINT);
                    if (!g_mouse_active)
                        mouse_place(rx[sel], ry[sel]);
                    first = redraw = 1;
                    break;
                case R_NEW_FEATURES:
                    pal_fade_down(0, 256);
                    fe_new_features(1);
                    if (!g_mouse_active)
                        mouse_place(rx[sel], ry[sel]);
                    first = redraw = 1;
                    break;
                case R_DONE:
                    done = 1;
                    break;
                case R_CANCEL:
                    memcpy(g_config + 9, keep, sizeof keep);
                    music_volume(config_word(CFG_MENU_VOLUME));   /* (0x721ec) */
                    done = 1;
                    break;
                }
            }
            released = ready = 0;
            held = 0;
            ticksince();
        } else if (k && ready) {
            if (k == 0x1b) {               /* as Cancel */
                fe_play_sound(0x48);
                memcpy(g_config + 9, keep, sizeof keep);
                music_volume(config_word(CFG_MENU_VOLUME));
                done = 1;
            } else if (k == 0x4800 || k == 0x5000) {
                /* up round to Done, down round from Done to the top (from Cancel to
                   the top) */
                fe_mouse_hide();
                sel = k == 0x4800 ? (sel == R_AUDIO ? R_DONE : sel >= R_DONE ? R_NEW_FEATURES : sel - 1)
                                  : (sel >= R_DONE ? R_AUDIO : sel + 1);
                mouse_place(rx[sel], ry[sel]);
                changed = 1;
            } else if ((k == 0x4b00 || k == 0x4d00) && sel >= R_DONE) {
                fe_mouse_hide();
                sel = sel == R_DONE ? R_CANCEL : R_DONE;
                mouse_place(rx[sel], ry[sel]);
                changed = 1;
            }
            ready = 0;
            held = 0;
            ticksince();
        } else if (!k)
            ready = 1;

        video_retrace();
        if (g_quit)
            done = 1;
        if (!done && (timedout() || (g_mouse_buttons == 2 && released))) {
            fe_play_sound(0x48);           /* 2 minutes, or the right button: as Done */
            done = 1;
        }
    }
    pal_fade_down(0, 256);
    fsh_free(&g_art);
    settimeout(12000);
    config_save();                         /* cfg_save_config_dat 0x3a134 */
    fe_mouse_save();
    return 0;
}

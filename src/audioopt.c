/* The audio screen (1995 TNFS.EXE 0x2a0a8..0x2ba8a): the music's and the sound
   effects' volumes on two bars, the speech, the card's mode and "3D enhanced".
   From the options screen (OPTION/AUDIO.QFS), the race menus' options and the pause
   menu (CHECK/CHKAUD.QFS, where it can change neither the mode nor 3D). Done keeps
   it all, Cancel and Esc put the settings back as they were. */
#include "audioopt.h"
#include "audio.h"
#include "config.h"
#include "fe.h"
#include "files.h"
#include "fsh.h"
#include "menu.h"
#include "sound.h"
#include "video.h"
#include <stdio.h>
#include <string.h>

enum { MUSIC, EFFECTS, SPEECH, MODE, SOUND_3D, DONE, CANCEL };

/* the mouse put on a row by the keys (TNFS.EXE 0x2a03f, 0x2a04d) */
static const int row_x[7] = { 240, 240, 240, 240, 240, 40, 565 };
static const int row_y[7] = { 113, 174, 234, 293, 353, 450, 450 };

/* the two bars: what each one sets, and where it is (0x132, y) */
static const int bar_at[2] = { CFG_MENU_VOLUME, CFG_SFX_VOLUME };
static const int bar_y[2] = { 0x6a, 0xa7 };

static fsh_file g_art;

static void art(const char *name, int see_through)
{
    shape s;
    if (fsh_find(&g_art, name, &s))
        fe_draw_shape(&s, see_through);
}

/* a value's picture from a table of names, by a setting kept inside it */
static void value(const char *const *names, int n, int v)
{
    art(names[v >= 0 && v < n ? v : 0], 0);
}

/* a bar: its trough (mubm / sebm, 186 by 17) at (0x132, y), and in it bar1 clipped
   to 0 <= wx < 186 at wx = pos - 0xb8 + x */
static void bar(int b, int pos)
{
    static const char *const bg_name[2] = { "mubm", "sebm" };
    shape bg, fill;
    int y0 = bar_y[b];

    if (!fsh_find(&g_art, bg_name[b], &bg) || !fsh_find(&g_art, "bar1", &fill))
        return;
    for (int y = 0; y < bg.h && y < 17; y++)
        for (int x = 0; x < bg.w && x < 186; x++)
            g_fb[(y0 + y) * g_fb_w + 0x132 + x] = bg.pixels[y * bg.w + x];
    for (int y = 0; y < fill.h && y < 17; y++)
        for (int x = 0; x < fill.w; x++) {
            int wx = pos - 0xb8 + x;
            if (wx >= 0 && wx < 186)
                g_fb[(y0 + y) * g_fb_w + 0x132 + wx] = fill.pixels[y * fill.w + x];
        }
}

static void draw(int sel, int where, const int pos[2])
{
    static const char *const mode_lit[3] = { "16bl", "8bsl", "8bml" };
    static const char *const mode_dark[3] = { "16bd", "8bsd", "8bmd" };
    static const char *const mode_dim[3] = { "16bm", "8bsm", "8bmm" };
    static const char *const speech_lit[2] = { "sofl", "sonl" };
    static const char *const speech_dark[2] = { "sofd", "sond" };
    static const char *const d3_lit[2] = { "3ofl", "3onl" };
    static const char *const d3_dark[2] = { "3ofd", "3ond" };
    static const char *const d3_dim[2] = { "3ofm", "3onm" };

    art("bgnd", 0);
    bar(0, pos[0]);
    bar(1, pos[1]);
    if (sel == MUSIC) {
        art("musl", 0);
        art("mubl", 1);
    }
    if (sel == EFFECTS) {
        art("sefl", 0);
        art("sebl", 1);
    }
    if (sel == SPEECH)
        art("spel", 0);
    value(sel == SPEECH ? speech_lit : speech_dark, 2, g_config[CFG_SPEECH] & 1);
    if (sel == MODE)
        art("audl", 0);
    value(sel == MODE ? mode_lit : mode_dark, 3, config_word(CFG_AUDIO_MODE));
    if (sel == SOUND_3D)
        art("3del", 0);
    value(sel == SOUND_3D ? d3_lit : d3_dark, 2, g_config[CFG_3D_SOUND] & 1);
    if (sel == DONE)
        art("donl", 0);
    if (sel == CANCEL)
        art("canl", 0);
    if (where == AUDIO_PAUSE) {
        art("audm", 0);
        value(mode_dim, 3, config_word(CFG_AUDIO_MODE));
        art("3dem", 0);
        value(d3_dim, 2, g_config[CFG_3D_SOUND] & 1);
    }
}

static void place(int sel)
{
    mouse_place(row_x[sel], row_y[sel]);
    fe_mouse_save();
}

/* a bar's place from its volume, 0 .. 184 */
static int bar_pos(int v)
{
    return v * 0xb8 / 0x7f;
}

/* a bar moved to pos: its volume pos * 127 / 184 (1 kept 1), heard at once */
static void bar_set(int b, int pos)
{
    int v = pos == 1 ? 1 : pos * 0x7f / 0xb8;
    if (b == 0) {
        config_set_word(CFG_MENU_VOLUME, v);
        config_set_word(CFG_MUSIC_VOLUME, v);
        music_volume(v);
    } else {
        config_set_word(CFG_SFX_VOLUME, v);
        fe_sfx_volume(v);
    }
}

/* a click or drag on a bar's box (x 0x122 .. 0x1f9): the bar to the pointer */
static int bar_click(int b, int *pos)
{
    static const int top[2] = { 0x6b, 0xa8 };
    static const int bot[2] = { 0x7b, 0xb8 };
    int mx, my, p, v;

    mouse_read(&mx, &my);
    if (mx < 0x122 || mx > 0x1f9 || my < top[b] || my > bot[b])
        return 0;
    p = mx - 0x132;
    p = p < 0 ? 0 : p > 0xb8 ? 0xb8 : p;
    v = p == 1 ? 1 : p * 0x7f / 0xb8;
    if (pos[b] == p && config_word(bar_at[b]) == v)
        return 0;
    pos[b] = p;
    if (fe_sound_muted()) {        /* F5's silence ends (the effects heard again) */
        fe_sound_unmute();
        fe_sfx_volume(config_word(CFG_SFX_VOLUME));
        music_volume(config_word(CFG_MENU_VOLUME));
    }
    bar_set(b, p);
    return 1;
}

int fe_audio_options(int where)
{
    unsigned char pal[768], keep[0xac];
    char path[256];
    int sel = MUSIC, old = MUSIC, redraw = 1, first = 1, changed = 0, done = 0;
    int ready = 1, released = 1, k;
    int mode = config_word(CFG_AUDIO_MODE), pos[2];
    unsigned held = 0;

    memcpy(keep, g_config + 9, sizeof keep);
    music_level_from(CFG_MENU_VOLUME);
    for (int b = 0; b < 2; b++)
        pos[b] = bar_pos(fe_sound_muted() ? fe_sound_kept(bar_at[b]) : config_word(bar_at[b]));
    place(MUSIC);
    snprintf(path, sizeof path, "%s/%s", art_dir(),
             where == AUDIO_OPTIONS ? "OPTION/AUDIO.QFS" : "CHECK/CHKAUD.QFS");
    if (!fsh_load(&g_art, path) || !fsh_palette(&g_art, 0, pal)) {
        fprintf(stderr, "renfs: %s is missing\n", path);
        return 0;
    }
    if (g_mouse_active)
        fe_mouse_read();
    fe_mouse_save();

    while (!done) {
        int mx, my, over = -1;

        /* the effects' bar chosen: sound 0x4a (1995 slot 4) over and over */
        if (sel != EFFECTS && old == EFFECTS)
            fe_test_sound_stop();
        else if (sel == EFFECTS && fe_test_sound_done())
            fe_play_sound(0x4a);

        /* the mouse picks a row by its height (TNFS.EXE 0x2a2c8..0x2a49f) */
        mouse_read(&mx, &my);
        if (my <= 0x90)
            over = MUSIC;
        else if (my >= 0x92 && my <= 0xcc)
            over = EFFECTS;
        else if (my >= 0xce && my <= 0x108)
            over = SPEECH;
        else if (my >= 0x10a && my <= 0x142 && where != AUDIO_PAUSE)
            over = MODE;
        else if (my >= 0x144 && my <= 0x1a4 && where != AUDIO_PAUSE)
            over = SOUND_3D;
        else if (mx <= 0x141 && my >= 0x1a6 && my <= 0x1e0)
            over = DONE;
        else if (mx >= 0x143 && my >= 0x1a6 && my <= 0x1df)
            over = CANCEL;
        if (over >= 0 && over != sel) {
            old = sel;
            sel = over;
            changed = 1;
        }

        if (redraw) {
            draw(sel, where, pos);
            mouse_show(1);
            g_mouse_active = 1;
            if (first) {
                if (g_mouse_active)
                    fe_mouse_read();
                pal_fade_up(pal, 0, 256);
                fe_styles_init();
                first = 0;
            }
            settimeout(12000);
            redraw = changed = 0;
        }
        if (changed) {
            fe_play_sound(0x47);
            if (sel != MUSIC && sel != EFFECTS) {
                if (old == MUSIC || old == EFFECTS)
                    ready = released = 0;
                if (old == EFFECTS)
                    fe_test_sound_stop();
                old = sel;
            }
            settimeout(12000);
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

        if (g_mouse_buttons == 1 && (sel == MUSIC || sel == EFFECTS)) {
            if (bar_click(sel, pos)) {
                settimeout(12000);
                redraw = 1;
            }
        } else if (k == 0x20 || k == 0x0d || (g_mouse_buttons == 1 && released)) {
            fe_mouse_press();
            if (ready) {
                switch (sel) {
                case MUSIC:
                case EFFECTS:
                    if (bar_click(sel, pos))
                        redraw = 1;
                    break;
                case SPEECH:
                case SOUND_3D:
                    fe_play_sound(0x48);
                    g_config[sel == SPEECH ? CFG_SPEECH : CFG_3D_SOUND] ^= 1;
                    redraw = 1;
                    released = ready = 0;
                    place(sel);
                    break;
                case MODE:                 /* the card set up again in its next mode */
                    fe_play_sound(0x48);
                    config_set_word(CFG_AUDIO_MODE, (config_word(CFG_AUDIO_MODE) + 1) % 3);
                    mode = config_word(CFG_AUDIO_MODE);
                    fe_message_box(g_german ? "Wechsle audio-modus" : "Changing audio mode");
                    music_stop_now();
                    fe_sound_bank_free();
                    audio_mode(mode);
                    music_start(where == AUDIO_PAUSE ? "PAUSE.ASF" : "CC.ASF");
                    music_volume(config_word(CFG_MENU_VOLUME));
                    fe_sound_bank_load();
                    place(sel);
                    redraw = 1;
                    released = ready = 0;
                    break;
                case DONE:
                    fe_play_sound(0x48);
                    done = 1;
                    break;
                case CANCEL:
                    fe_play_sound(0x48);
                    memcpy(g_config + 9, keep, sizeof keep);
                    music_volume(config_word(CFG_MENU_VOLUME));
                    fe_sfx_volume(config_word(CFG_SFX_VOLUME));
                    done = 1;
                    break;
                }
            }
            held = 0;
            ticksince();
        } else if (k && ready) {
            if (k == 0x1b) {               /* as Cancel */
                if (sel == EFFECTS)
                    fe_test_sound_stop();
                fe_play_sound(0x48);
                memcpy(g_config + 9, keep, sizeof keep);
                music_volume(config_word(CFG_MENU_VOLUME));
                fe_sfx_volume(config_word(CFG_SFX_VOLUME));
                done = 1;
            } else if (k == 0x4800) {      /* up: from Cancel as from Done, round to Done */
                fe_mouse_hide();
                old = sel;
                sel = (sel == CANCEL ? DONE : sel) - 1;
                if (sel < 0)
                    sel = DONE;
                if (where == AUDIO_PAUSE && sel == SOUND_3D)
                    sel = SPEECH;
                place(sel);
                changed = 1;
                ready = 0;
            } else if (k == 0x5000) {      /* down: from the buttons to the top */
                fe_mouse_hide();
                old = sel;
                sel = sel == CANCEL ? MUSIC : (sel + 1) % 6;
                if (where == AUDIO_PAUSE && sel == MODE)
                    sel = DONE;
                place(sel);
                changed = 1;
                ready = 0;
            } else if (k == 0x4b00 || k == 0x4d00) {
                int step = k == 0x4b00 ? -1 : 1;
                if (sel == MUSIC || sel == EFFECTS) {
                    int b = sel;
                    fe_mouse_hide();
                    if (fe_sound_muted()) {
                        fe_sound_unmute();
                        fe_sfx_volume(config_word(CFG_SFX_VOLUME));
                        music_volume(config_word(CFG_MENU_VOLUME));
                    }
                    if ((step < 0 && pos[b] > 0) || (step > 0 && pos[b] < 0xb8))
                        pos[b] += step;
                    bar_set(b, pos[b]);
                    redraw = 1;
                    place(sel);
                } else if (sel == DONE || sel == CANCEL) {
                    fe_mouse_hide();
                    old = sel;
                    sel = sel == DONE ? CANCEL : DONE;
                    changed = 1;
                    place(sel);
                    ready = 0;
                }
            }
            held = 0;
            ticksince();
        } else if (!k)
            ready = 1;

        video_retrace();
        if (g_quit)
            done = 1;
        if (!done && !first && (timedout() || (g_mouse_buttons == 2 && released))) {
            if (sel == EFFECTS)
                fe_test_sound_stop();
            fe_play_sound(0x48);
            done = 1;
        }
    }
    pal_fade_down(0, 256);
    fsh_free(&g_art);
    fe_test_sound_stop();
    music_level_from(CFG_MENU_VOLUME);
    if (config_word(CFG_AUDIO_MODE) != mode) {
        /* Cancel put another mode back: the card set up again */
        music_fade_out();
        fe_sound_bank_free();
        music_wait_end();
        audio_mode(config_word(CFG_AUDIO_MODE));
        fe_sound_bank_load();
        music_start(where == AUDIO_PAUSE ? "PAUSE.ASF" : "CC.ASF");
    }
    music_volume(config_word(CFG_MENU_VOLUME));
    settimeout(12000);
    fe_mouse_save();
    return 0;
}

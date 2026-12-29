/* The game's files: the data folder is the CD's files as they are (NFSSE/); DOS names
   are upper case but the program asks for them in any case, so every part of a path is
   matched against the folder's entries without regard to case. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "files.h"
#include <SDL.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define mkdir(d, mode) _mkdir(d)
#endif

int g_german;

static char g_data[1024], g_home[1024];

const char *files_data(void) { return g_data; }

/* dir/name, with name's real case in dir; 0 if not there */
static int find_in(const char *dir, const char *name, char *out, size_t size)
{
    int n;
    DIR *d = opendir(dir);
    struct dirent *e;
    int found = 0;
    if (!d)
        return 0;
    while ((e = readdir(d))) {
        if (strcasecmp(e->d_name, name) == 0) {
            n = snprintf(out, size, "%s/%s", dir, e->d_name);
            found = n > 0 && (size_t)n < size;
            break;
        }
    }
    closedir(d);
    return found;
}

/* the real path of rel inside root */
static int resolve(const char *root, const char *rel, char *out, size_t size)
{
    char part[256], at[1024];
    snprintf(at, sizeof at, "%s", root);
    while (*rel) {
        size_t n = strcspn(rel, "/\\");
        if (n >= sizeof part)
            return 0;
        memcpy(part, rel, n);
        part[n] = 0;
        rel += n;
        while (*rel == '/' || *rel == '\\')
            rel++;
        if (n == 0)
            continue;
        if (!find_in(at, part, out, size))
            return 0;
        snprintf(at, sizeof at, "%s", out);
    }
    snprintf(out, size, "%s", at);
    return 1;
}

int files_holds_game(const char *dir)
{
    char p[1024];
    if (!dir || !*dir)
        return 0;
    return resolve(dir, "TNFS.EXE", p, sizeof p) &&
           resolve(dir, "FRONTEND/ART/TITLE.QFS", p, sizeof p);
}

int files_init(const char *data_arg, const char *home_arg)
{
    const char *tries[10];
    char beside[1024] = "";
    char beside_gamedata[1024] = "";
    char beside_cd[1024] = "";
#ifdef __APPLE__
    char in_home_gd[1024] = "";
    char in_home_cd[1024] = "";
#endif
    int n = 0;

    if (home_arg)
        snprintf(g_home, sizeof g_home, "%s", home_arg);
    else if (getenv("RENFS_HOME"))
        snprintf(g_home, sizeof g_home, "%s", getenv("RENFS_HOME"));
#ifdef _WIN32
    else if (getenv("APPDATA"))
        snprintf(g_home, sizeof g_home, "%s/renfs95", getenv("APPDATA"));
#endif
#ifdef __APPLE__
    else if (getenv("HOME"))
        snprintf(g_home, sizeof g_home, "%s/Library/Application Support/renfs95", getenv("HOME"));
#else
    else if (getenv("HOME"))
        snprintf(g_home, sizeof g_home, "%s/.config/renfs95", getenv("HOME"));
#endif
    else
        snprintf(g_home, sizeof g_home, ".");

    /* a folder asked for is that folder or none */
    int asked = data_arg || (getenv("RENFS_DATA") && *getenv("RENFS_DATA"));
    if (data_arg)
        tries[n++] = data_arg;
    else if (getenv("RENFS_DATA") && *getenv("RENFS_DATA"))
        tries[n++] = getenv("RENFS_DATA");
    else {
        tries[n++] = ".";
        tries[n++] = "gamedata";
        tries[n++] = "cd_1995";
    }
    if (!asked) {
        char *base = SDL_GetBasePath();
        if (base) {
#ifdef __APPLE__
            /* in ReNFS95.app the base is the bundle's Contents/Resources/: beside the bundle */
            size_t len = strlen(base);
            static const char res[] = ".app/Contents/Resources/";
            if (len > sizeof res - 1 && !strcmp(base + len - (sizeof res - 1), res)) {
                char *end = base + len - (sizeof res - 1);
                while (end > base && end[-1] != '/')
                    end--;
                *end = 0;
            }
#endif
            size_t blen = strlen(base);
            while (blen > 1 && (base[blen - 1] == '/' || base[blen - 1] == '\\'))
                base[--blen] = 0;
            snprintf(beside, sizeof beside, "%s", base);
            snprintf(beside_gamedata, sizeof beside_gamedata, "%s/gamedata", base);
            snprintf(beside_cd, sizeof beside_cd, "%s/cd_1995", base);
            SDL_free(base);
            tries[n++] = beside;
            tries[n++] = beside_gamedata;
            tries[n++] = beside_cd;
        }
#ifdef __APPLE__
        snprintf(in_home_gd, sizeof in_home_gd, "%s/gamedata", g_home);
        snprintf(in_home_cd, sizeof in_home_cd, "%s/cd_1995", g_home);
        tries[n++] = in_home_gd;
        tries[n++] = in_home_cd;
#endif
    }
    g_data[0] = 0;
    for (int i = 0; i < n; i++) {
        if (files_holds_game(tries[i])) {
            snprintf(g_data, sizeof g_data, "%s", tries[i]);
            break;
        }
    }

    if (getenv("RENFS_LANG") && strncasecmp(getenv("RENFS_LANG"), "de", 2) == 0)
        g_german = 1;
    return g_data[0] != 0;
}

const char *files_home(void)
{
    mkdir(g_home, 0755);           /* ~/.config (%APPDATA%, ~/Library/Application Support) is
                                      there already; one level is enough */
    return g_home;
}

int file_path(const char *rel, char *out, size_t size)
{
    return resolve(g_data, rel, out, size);
}

FILE *file_open(const char *rel)
{
    char path[1024];
    if (!resolve(g_data, rel, path, sizeof path))
        return 0;
    return fopen(path, "rb");
}

static unsigned char *load_path(const char *path, long *len)
{
    FILE *f = fopen(path, "rb");
    unsigned char *d;
    long n;
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    d = malloc(n + 16);            /* a little more: readers may look a few bytes past */
    if (d && fread(d, 1, n, f) != (size_t)n) {
        free(d);
        d = 0;
    }
    fclose(f);
    if (d) {
        memset(d + n, 0, 16);
        if (len)
            *len = n;
    }
    return d;
}

unsigned char *file_load(const char *rel, long *len)
{
    char path[1024];
    if (!resolve(g_data, rel, path, sizeof path))
        return 0;
    return load_path(path, len);
}

unsigned char *file_load_asset(const char *rel, long *len)
{
    unsigned char *d;
    char *base;
    char path[1024];

    if ((d = file_load(rel, len)))
        return d;
    base = SDL_GetBasePath();
    if (base) {
        size_t blen = strlen(base);
        while (blen > 1 && (base[blen - 1] == '/' || base[blen - 1] == '\\'))
            base[--blen] = 0;
        snprintf(path, sizeof path, "%s/%s", base, rel);
        if ((d = load_path(path, len))) {
            SDL_free(base);
            return d;
        }
        snprintf(path, sizeof path, "%s/../../%s", base, rel);
        if ((d = load_path(path, len))) {
            SDL_free(base);
            return d;
        }
        SDL_free(base);
    }
    return load_path(rel, len);
}

static void cfg_path(char *path, size_t n)
{
    snprintf(path, n, "%s/renfs.cfg", files_home());
}

int files_cfg_get(const char *name, int dflt)
{
    char path[1100], line[256], fmt[80];
    FILE *f;
    int v = dflt;

    cfg_path(path, sizeof path);
    if (!(f = fopen(path, "r")))
        return dflt;
    snprintf(fmt, sizeof fmt, "%s %%d", name);
    while (fgets(line, sizeof line, f))
        sscanf(line, fmt, &v);
    fclose(f);
    return v;
}

void files_cfg_set(const char *name, int value)
{
    char path[1100], line[256], all[8192];
    size_t n = 0, len = strlen(name);
    int done = 0;
    FILE *f;

    cfg_path(path, sizeof path);
    all[0] = 0;
    if ((f = fopen(path, "r"))) {
        while (fgets(line, sizeof line, f)) {
            if (!strncmp(line, name, len) && line[len] == ' ') {
                if (done)
                    continue;
                snprintf(line, sizeof line, "%s %d\n", name, value);
                done = 1;
            }
            if (n + strlen(line) < sizeof all) {
                strcpy(all + n, line);
                n += strlen(line);
            }
        }
        fclose(f);
    }
    if (!done)
        snprintf(all + n, sizeof all - n, "%s %d\n", name, value);
    if ((f = fopen(path, "w"))) {
        fputs(all, f);
        fclose(f);
    }
}

void files_cfg_init(void)
{
    char path[1100];
    FILE *f;

    cfg_path(path, sizeof path);
    if ((f = fopen(path, "r"))) {
        fclose(f);
        return;
    }
    if ((f = fopen(path, "w"))) {
        fputs("# ReNFS's own settings\n"
              "# smooth 1: the race drawn at every retrace, its motion between the\n"
              "# race's steps (F11 in a race); 0: as the original, a new picture a step\n"
              "smooth 1\n"
              "# fullscreen 1: the whole screen; 0: a window (Alt+Enter switches)\n"
              "fullscreen 0\n"
              "# width, height: window or fullscreen display resolution (0 = original; non-zero also scales 3D race view)\n"
              "width 0\n"
              "height 0\n"
              "# extend_screen 1: fill empty bottom space in outside-car view and extend\n"
              "# widescreen horizontally (Hor+); 0: original 4:3 framed view\n"
              "extend_screen 0\n"
              "# car_render_dist 1: render cars in 3D at 3x distance; 0: original distance\n"
              "car_render_dist 0\n"
              "# scene_dist 0..3: road/scenery draw distance (0=off, 1=2x, 2=3x, 3=4x)\n"
              "scene_dist 0\n"
              "# other_car_physics 1: drive opponents, police and traffic with the player's\n"
              "# full car physics; 0: original computer driving\n"
              "other_car_physics 0\n"
              "# traffic_density 0..100: traffic multiplier in tenths (10=1.0x normal, 100=10.0x, 0=off)\n"
              "traffic_density 10\n"
              "# max_police 1..10: maximum simultaneous police cars\n"
              "max_police 1\n"
              "# police_freq 0..100: police spawn frequency in tenths (10=1.0x normal, 100=10.0x, 0=off)\n"
              "police_freq 10\n"
              "# police_speed 75..200: police speed percent (100=1.00x normal, 75=0.75x, 200=2.00x)\n"
              "police_speed 100\n"
              "# police_natural_stop 1: police must physically brake in front of player instead of auto-slowing player; 0: original\n"
              "police_natural_stop 0\n"
              "# full_mirror 1: render rear-view mirror at full forward distance; 0: original\n"
              "full_mirror 0\n"
              "# keep_dash 1: keep dashboard view when crashing/turning (enables full_mirror)\n"
              "keep_dash 0\n"
              "# mirror_all_cameras 1: show rear-view mirror in outside cameras below status bar; 0: cockpit only\n"
              "mirror_all_cameras 0\n"
              "# improved_sky 1: use upscaled horizon sky assets on all tracks; 0: original sky\n"
              "improved_sky 0\n"
              "# steer_turn_speed 10..300: steering wheel turn speed percentage (100 = original, 300 = 3x)\n"
              "steer_turn_speed 100\n"
              "# steer_return_speed 10..300: steering wheel return-to-center speed percentage (100 = original, 300 = 3x)\n"
              "steer_return_speed 100\n"
              "# forcefeedback 0..100: the strength of a pad's rumble and a wheel's\n"
              "# force feedback; 0 none\n"
              "forcefeedback 100\n", f);
        fclose(f);
    }
}

void files_error(const char *text)
{
    const char *drv = SDL_getenv("SDL_VIDEODRIVER");

    fprintf(stderr, "renfs: %s\n", text);
    if (!drv || strcmp(drv, "dummy"))
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ReNFS", text, 0);
}

const char *art_dir(void)
{
    return g_german ? "FRONTEND/GART" : "FRONTEND/ART";
}

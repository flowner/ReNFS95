/* First-run game data importer for ReNFS95.
   Supports:
     - Folder or CD/DVD drive recursive copy
     - Pure-C ISO 9660 / Raw MODE1-2352 / MODE2-2352 (.iso, .bin, .img) extraction
     - Auto-detection of a CD image placed in the target directory
     - Native file/folder pickers on Windows, Linux (zenity/kdialog/tty), macOS (osascript)
     - SDL2 progress bar window during copy/extraction
   Only imports the 4 required game entries: TNFS.EXE, FRONTEND, GAMEDATA, SIMDATA. */
#define _FILE_OFFSET_BITS 64
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "import.h"
#include "files.h"
#include <SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#define MKDIR_ONE(d) _mkdir(d)
#define FSEEK64(f, off, w) _fseeki64((f), (long long)(off), (w))
#else
#include <unistd.h>
#define MKDIR_ONE(d) mkdir((d), 0755)
#define FSEEK64(f, off, w) fseeko((f), (off_t)(off), (w))
#endif

static const char *const kRequiredEntries[] = {
    "TNFS.EXE",
    "FRONTEND",
    "GAMEDATA",
    "SIMDATA",
};
static const int kNumRequired = 4;

static int is_required_entry(const char *name)
{
    for (int i = 0; i < kNumRequired; i++) {
        if (strcasecmp(name, kRequiredEntries[i]) == 0)
            return 1;
    }
    return 0;
}

static int has_iso_ext(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (!dot)
        return 0;
    return strcasecmp(dot, ".iso") == 0 ||
           strcasecmp(dot, ".bin") == 0 ||
           strcasecmp(dot, ".img") == 0;
}

static void trim_crlf(char *s)
{
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = 0;
}

static void strip_trailing_sep(char *s)
{
    size_t n = strlen(s);
    while (n > 1 && (s[n - 1] == '/' || s[n - 1] == '\\')) {
#ifdef _WIN32
        if (n == 3 && s[1] == ':')
            break;
#endif
        s[--n] = 0;
    }
}

static int mkdir_p(const char *path)
{
    char tmp[1024];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof tmp)
        return 0;
    memcpy(tmp, path, len + 1);
    strip_trailing_sep(tmp);
    for (char *p = tmp + 1; *p; p++) {
#ifdef _WIN32
        if (p == tmp + 2 && tmp[1] == ':')
            continue;
#endif
        if (*p == '/' || *p == '\\') {
            char saved = *p;
            *p = 0;
            if (MKDIR_ONE(tmp) != 0 && errno != EEXIST) {
                struct stat st;
                if (stat(tmp, &st) != 0 || !S_ISDIR(st.st_mode))
                    return 0;
            }
            *p = saved;
        }
    }
    if (MKDIR_ONE(tmp) != 0 && errno != EEXIST) {
        struct stat st;
        if (stat(tmp, &st) != 0 || !S_ISDIR(st.st_mode))
            return 0;
    }
    return 1;
}

static int is_directory(const char *path)
{
    struct stat st;
    if (!path || !*path)
        return 0;
    if (stat(path, &st) != 0)
        return 0;
    return S_ISDIR(st.st_mode) != 0;
}

static int same_directory(const char *a, const char *b)
{
#ifdef _WIN32
    char ra[MAX_PATH], rb[MAX_PATH];
    if (!_fullpath(ra, a, sizeof ra) || !_fullpath(rb, b, sizeof rb))
        return 0;
    strip_trailing_sep(ra);
    strip_trailing_sep(rb);
    return strcasecmp(ra, rb) == 0;
#else
    char ra[4096], rb[4096];
    if (!realpath(a, ra) || !realpath(b, rb))
        return 0;
    strip_trailing_sep(ra);
    strip_trailing_sep(rb);
    return strcmp(ra, rb) == 0;
#endif
}

/* ---- Progress bar window ---- */

typedef struct {
    SDL_Window *win;
    SDL_Renderer *ren;
    uint64_t total;
    uint64_t done;
    uint64_t since_ui;
    int last_pct;
    int cancelled;
    int sdl_started;
} progress_ctx;

static int is_headless(void)
{
    const char *drv = getenv("SDL_VIDEODRIVER");
    return drv && strcmp(drv, "dummy") == 0;
}

static void progress_open(progress_ctx *p, uint64_t total)
{
    memset(p, 0, sizeof *p);
    p->total = total;
    p->last_pct = -1;
    if (is_headless())
        return;
    if (!(SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO)) {
        if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0)
            return;
        p->sdl_started = 1;
    }
    p->win = SDL_CreateWindow("ReNFS95 - Copying game files (0%)",
                              SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              520, 120, SDL_WINDOW_SHOWN);
    if (p->win)
        p->ren = SDL_CreateRenderer(p->win, -1, SDL_RENDERER_SOFTWARE);
}

static void progress_draw(progress_ctx *p, const char *label)
{
    int pct = 0;
    if (p->total > 0) {
        uint64_t v = (p->done * 100u) / p->total;
        pct = v > 100u ? 100 : (int)v;
    }
    if (!p->win)
        return;

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT)
            p->cancelled = 1;
    }

    if (pct != p->last_pct) {
        char title[128];
        snprintf(title, sizeof title, "ReNFS95 - %s (%d%%)",
                 label ? label : "Copying game files", pct);
        SDL_SetWindowTitle(p->win, title);
        p->last_pct = pct;
    }

    if (p->ren) {
        SDL_SetRenderDrawColor(p->ren, 24, 24, 28, 255);
        SDL_RenderClear(p->ren);

        /* Progress bar frame */
        SDL_Rect frame = { 30, 44, 460, 32 };
        SDL_SetRenderDrawColor(p->ren, 90, 96, 110, 255);
        SDL_RenderDrawRect(p->ren, &frame);

        /* Progress bar fill */
        int fill_w = (int)((454LL * pct) / 100);
        if (fill_w > 0) {
            SDL_Rect fill = { 33, 47, fill_w, 26 };
            SDL_SetRenderDrawColor(p->ren, 40, 148, 224, 255);
            SDL_RenderFillRect(p->ren, &fill);
        }
        SDL_RenderPresent(p->ren);
    }
}

static void progress_add(progress_ctx *p, uint64_t bytes, const char *label)
{
    p->done += bytes;
    p->since_ui += bytes;
    if (p->since_ui >= 262144u || p->done >= p->total) {
        p->since_ui = 0;
        progress_draw(p, label);
    }
}

static void progress_close(progress_ctx *p)
{
    if (p->ren)
        SDL_DestroyRenderer(p->ren);
    if (p->win)
        SDL_DestroyWindow(p->win);
    if (p->sdl_started)
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    memset(p, 0, sizeof *p);
}

/* ---- Pure-C ISO 9660 / Raw CD image extractor ---- */

typedef struct {
    FILE *f;
    uint32_t sector_size;
    uint32_t user_offset;
    uint32_t root_lba;
    uint32_t root_size;
} iso_reader;

static uint32_t rd_u32_le(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int iso_read_sector(iso_reader *iso, uint32_t lba, unsigned char out[2048])
{
    uint64_t off = (uint64_t)lba * iso->sector_size + iso->user_offset;
    if (FSEEK64(iso->f, off, SEEK_SET) != 0)
        return 0;
    return fread(out, 1, 2048, iso->f) == 2048;
}

static int iso_open(iso_reader *iso, const char *path)
{
    static const struct {
        uint32_t sector_size;
        uint32_t user_offset;
    } layouts[3] = {
        { 2048, 0 },   /* Standard ISO 9660 */
        { 2352, 16 },  /* Raw MODE1/2352 (.bin / .img) */
        { 2352, 24 },  /* Raw MODE2/2352 XA Form 1 */
    };
    unsigned char pvd[2048];
    memset(iso, 0, sizeof *iso);
    iso->f = fopen(path, "rb");
    if (!iso->f)
        return 0;

    for (int i = 0; i < 3; i++) {
        iso->sector_size = layouts[i].sector_size;
        iso->user_offset = layouts[i].user_offset;
        if (iso_read_sector(iso, 16, pvd) && memcmp(pvd, "\x01" "CD001", 6) == 0) {
            iso->root_lba = rd_u32_le(pvd + 156 + 2);
            iso->root_size = rd_u32_le(pvd + 156 + 10);
            if (iso->root_size > 0 && iso->root_size < 64u * 1024u * 1024u)
                return 1;
        }
    }
    fclose(iso->f);
    iso->f = NULL;
    return 0;
}

static void iso_close(iso_reader *iso)
{
    if (iso->f) {
        fclose(iso->f);
        iso->f = NULL;
    }
}

static void iso_clean_name(const unsigned char *raw, size_t raw_len, char *out, size_t out_sz)
{
    size_t n = 0;
    for (size_t i = 0; i < raw_len && n + 1 < out_sz; i++) {
        if (raw[i] == ';')
            break;
        out[n++] = (char)raw[i];
    }
    out[n] = 0;
}

static int iso_read_dir(iso_reader *iso, uint32_t lba, uint32_t size, unsigned char **buf_out)
{
    uint32_t sectors = (size + 2047u) / 2048u;
    unsigned char *buf = (unsigned char *)malloc((size_t)sectors * 2048u);
    if (!buf)
        return 0;
    for (uint32_t s = 0; s < sectors; s++) {
        if (!iso_read_sector(iso, lba + s, buf + (size_t)s * 2048u)) {
            free(buf);
            return 0;
        }
    }
    *buf_out = buf;
    return 1;
}

static int iso_find_path(iso_reader *iso, const char *rel, uint32_t *out_lba, uint32_t *out_size, int *out_isdir)
{
    uint32_t cur_lba = iso->root_lba;
    uint32_t cur_size = iso->root_size;
    int cur_isdir = 1;
    char part[256];

    while (*rel) {
        size_t plen = strcspn(rel, "/\\");
        if (plen == 0) {
            rel++;
            continue;
        }
        if (plen >= sizeof part || !cur_isdir)
            return 0;
        memcpy(part, rel, plen);
        part[plen] = 0;
        rel += plen;
        while (*rel == '/' || *rel == '\\')
            rel++;

        unsigned char *buf = NULL;
        if (!iso_read_dir(iso, cur_lba, cur_size, &buf))
            return 0;

        uint32_t pos = 0;
        int found = 0;
        while (pos < cur_size) {
            uint8_t rec_len = buf[pos];
            if (rec_len == 0) {
                pos = ((pos / 2048u) + 1u) * 2048u;
                continue;
            }
            if (pos + rec_len > cur_size || rec_len < 33)
                break;
            uint8_t name_len = buf[pos + 32];
            if (pos + 33 + name_len <= cur_size) {
                const unsigned char *raw = buf + pos + 33;
                if (!(name_len == 1 && (raw[0] == 0 || raw[0] == 1))) {
                    char name[256];
                    iso_clean_name(raw, name_len, name, sizeof name);
                    if (strcasecmp(name, part) == 0) {
                        cur_lba = rd_u32_le(buf + pos + 2);
                        cur_size = rd_u32_le(buf + pos + 10);
                        cur_isdir = (buf[pos + 25] & 2) != 0;
                        found = 1;
                        break;
                    }
                }
            }
            pos += rec_len;
        }
        free(buf);
        if (!found)
            return 0;
    }

    if (out_lba)
        *out_lba = cur_lba;
    if (out_size)
        *out_size = cur_size;
    if (out_isdir)
        *out_isdir = cur_isdir;
    return 1;
}

static int iso_is_valid_nfs95(const char *path)
{
    iso_reader iso;
    if (!iso_open(&iso, path))
        return 0;
    int isdir = 0;
    int ok = iso_find_path(&iso, "TNFS.EXE", NULL, NULL, &isdir) && !isdir &&
             iso_find_path(&iso, "FRONTEND/ART/TITLE.QFS", NULL, NULL, &isdir) && !isdir;
    iso_close(&iso);
    return ok;
}

static int iso_walk_extract(iso_reader *iso, uint32_t lba, uint32_t size,
                            const char *dst_dir, int depth, int count_only,
                            uint64_t *byte_total, progress_ctx *prog)
{
    if (depth > 16)
        return 0;
    unsigned char *buf = NULL;
    if (!iso_read_dir(iso, lba, size, &buf))
        return 0;

    uint32_t pos = 0;
    int ok = 1;
    while (pos < size && ok) {
        if (prog && prog->cancelled) {
            ok = 0;
            break;
        }
        uint8_t rec_len = buf[pos];
        if (rec_len == 0) {
            pos = ((pos / 2048u) + 1u) * 2048u;
            continue;
        }
        if (pos + rec_len > size || rec_len < 33)
            break;
        uint8_t name_len = buf[pos + 32];
        if (pos + 33 + name_len <= size) {
            const unsigned char *raw = buf + pos + 33;
            if (!(name_len == 1 && (raw[0] == 0 || raw[0] == 1))) {
                char name[256];
                iso_clean_name(raw, name_len, name, sizeof name);
                if (depth > 0 || is_required_entry(name)) {
                    uint32_t elba = rd_u32_le(buf + pos + 2);
                    uint32_t esize = rd_u32_le(buf + pos + 10);
                    int isdir = (buf[pos + 25] & 2) != 0;
                    char out_path[1024];
                    int n = snprintf(out_path, sizeof out_path, "%s/%s", dst_dir, name);
                    if (n > 0 && (size_t)n < sizeof out_path) {
                        if (isdir) {
                            if (!count_only && !mkdir_p(out_path)) {
                                ok = 0;
                            } else {
                                ok = iso_walk_extract(iso, elba, esize, out_path, depth + 1,
                                                      count_only, byte_total, prog);
                            }
                        } else if (count_only) {
                            *byte_total += esize;
                        } else {
                            FILE *out = fopen(out_path, "wb");
                            if (!out) {
                                ok = 0;
                            } else {
                                unsigned char sec[2048];
                                uint32_t rem = esize;
                                uint32_t clba = elba;
                                while (rem > 0) {
                                    if (prog && prog->cancelled) {
                                        ok = 0;
                                        break;
                                    }
                                    if (!iso_read_sector(iso, clba, sec)) {
                                        ok = 0;
                                        break;
                                    }
                                    uint32_t chunk = rem < 2048u ? rem : 2048u;
                                    if (fwrite(sec, 1, chunk, out) != chunk) {
                                        ok = 0;
                                        break;
                                    }
                                    rem -= chunk;
                                    clba++;
                                    if (prog)
                                        progress_add(prog, chunk, "Extracting disc image");
                                }
                                fclose(out);
                            }
                        }
                    }
                }
            }
        }
        pos += rec_len;
    }

    free(buf);
    return ok;
}

static int import_from_iso(const char *iso_path, const char *dest_dir)
{
    iso_reader iso;
    if (!iso_open(&iso, iso_path)) {
        files_error("The selected file is not a valid ISO 9660 or raw 2352-byte CD image.");
        return 0;
    }
    int isdir = 0;
    if (!iso_find_path(&iso, "TNFS.EXE", NULL, NULL, &isdir) || isdir ||
        !iso_find_path(&iso, "FRONTEND/ART/TITLE.QFS", NULL, NULL, &isdir) || isdir) {
        iso_close(&iso);
        files_error("The selected disc image does not contain The Need for Speed (1995) (TNFS.EXE missing).");
        return 0;
    }
    if (!mkdir_p(dest_dir)) {
        iso_close(&iso);
        files_error("Could not create the destination folder for game files.");
        return 0;
    }

    uint64_t total_bytes = 0;
    if (!iso_walk_extract(&iso, iso.root_lba, iso.root_size, dest_dir, 0, 1, &total_bytes, NULL)) {
        iso_close(&iso);
        files_error("Failed to read directory structure from the disc image.");
        return 0;
    }

    progress_ctx prog;
    progress_open(&prog, total_bytes);
    progress_draw(&prog, "Extracting disc image");
    int ok = iso_walk_extract(&iso, iso.root_lba, iso.root_size, dest_dir, 0, 0, NULL, &prog);
    int cancelled = prog.cancelled;
    progress_close(&prog);
    iso_close(&iso);

    if (!ok) {
        if (!cancelled)
            files_error("Failed while extracting game files from the disc image.");
        return 0;
    }
    return files_holds_game(dest_dir);
}

/* ---- Directory / CD Drive recursive copier ---- */

static int copy_file_stream(const char *src, const char *dst, progress_ctx *prog)
{
    FILE *in = fopen(src, "rb");
    if (!in)
        return 0;
    FILE *out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return 0;
    }
    unsigned char buf[65536];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
        if (prog && prog->cancelled) {
            ok = 0;
            break;
        }
        if (fwrite(buf, 1, n, out) != n) {
            ok = 0;
            break;
        }
        if (prog)
            progress_add(prog, (uint64_t)n, "Copying game files");
    }
    if (ferror(in))
        ok = 0;
    fclose(in);
    if (fclose(out) != 0)
        ok = 0;
    return ok;
}

static int dir_walk_copy(const char *src_dir, const char *dst_dir, int depth,
                         int count_only, uint64_t *byte_total, progress_ctx *prog)
{
    if (depth > 16)
        return 0;
    DIR *d = opendir(src_dir);
    if (!d)
        return 0;

    struct dirent *e;
    int ok = 1;
    while ((e = readdir(d)) && ok) {
        if (prog && prog->cancelled) {
            ok = 0;
            break;
        }
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (depth == 0 && !is_required_entry(e->d_name))
            continue;

        char sp[1024], dp[1024];
        int sn = snprintf(sp, sizeof sp, "%s/%s", src_dir, e->d_name);
        int dn = snprintf(dp, sizeof dp, "%s/%s", dst_dir, e->d_name);
        if (sn <= 0 || (size_t)sn >= sizeof sp || dn <= 0 || (size_t)dn >= sizeof dp) {
            ok = 0;
            break;
        }
        struct stat st;
        if (stat(sp, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            if (!count_only && !mkdir_p(dp)) {
                ok = 0;
            } else {
                ok = dir_walk_copy(sp, dp, depth + 1, count_only, byte_total, prog);
            }
        } else if (S_ISREG(st.st_mode)) {
            if (count_only) {
                *byte_total += (uint64_t)st.st_size;
            } else {
                ok = copy_file_stream(sp, dp, prog);
            }
        }
    }
    closedir(d);
    return ok;
}

static int import_from_dir(const char *src_dir, const char *dest_dir)
{
    if (!files_holds_game(src_dir)) {
        files_error("The selected folder does not contain The Need for Speed (1995) "
                    "(TNFS.EXE and FRONTEND/ART/TITLE.QFS are required).");
        return 0;
    }
    if (!mkdir_p(dest_dir)) {
        files_error("Could not create the destination folder for game files.");
        return 0;
    }
    if (same_directory(src_dir, dest_dir))
        return 1;

    uint64_t total_bytes = 0;
    if (!dir_walk_copy(src_dir, dest_dir, 0, 1, &total_bytes, NULL)) {
        files_error("Failed to scan the selected folder for game files.");
        return 0;
    }

    progress_ctx prog;
    progress_open(&prog, total_bytes);
    progress_draw(&prog, "Copying game files");
    int ok = dir_walk_copy(src_dir, dest_dir, 0, 0, NULL, &prog);
    int cancelled = prog.cancelled;
    progress_close(&prog);

    if (!ok) {
        if (!cancelled)
            files_error("Failed while copying game files.");
        return 0;
    }
    return files_holds_game(dest_dir);
}

int import_from_path(const char *src_path, const char *dest_dir)
{
    if (!src_path || !*src_path || !dest_dir || !*dest_dir)
        return 0;
    if (is_directory(src_path))
        return import_from_dir(src_path, dest_dir);
    return import_from_iso(src_path, dest_dir);
}

/* ---- Auto-detect a CD image inside dest_dir ---- */

static int find_local_iso(const char *dir, char *out, size_t out_sz)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    struct dirent *e;
    int found = 0;
    while ((e = readdir(d))) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (!has_iso_ext(e->d_name))
            continue;
        char cand[1024];
        int n = snprintf(cand, sizeof cand, "%s/%s", dir, e->d_name);
        if (n > 0 && (size_t)n < sizeof cand && !is_directory(cand) && iso_is_valid_nfs95(cand)) {
            snprintf(out, out_sz, "%s", cand);
            found = 1;
            break;
        }
    }
    closedir(d);
    return found;
}

/* ---- Native cross-platform file/folder pickers ---- */

#if !defined(_WIN32) && !defined(__APPLE__)
static int cmd_exists(const char *cmd)
{
    char check[128];
    snprintf(check, sizeof check, "command -v %s >/dev/null 2>&1", cmd);
    return system(check) == 0;
}

static int run_picker_cmd(const char *cmd, char *out, size_t out_sz)
{
    FILE *p = popen(cmd, "r");
    if (!p)
        return 0;
    out[0] = 0;
    if (fgets(out, (int)out_sz, p))
        trim_crlf(out);
    int rc = pclose(p);
    return rc == 0 && out[0] != 0;
}
#endif

static int has_gui_picker(void)
{
#if defined(_WIN32) || defined(__APPLE__)
    return 1;
#else
    return cmd_exists("zenity") || cmd_exists("kdialog");
#endif
}

static int pick_folder(char *out, size_t out_sz)
{
    out[0] = 0;
#ifdef _WIN32
    BROWSEINFOA bi;
    memset(&bi, 0, sizeof bi);
    bi.lpszTitle = "Select The Need for Speed (1995) folder or CD/DVD drive:";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_NONEWFOLDERBUTTON;
    LPITEMIDLIST pidl = SHBrowseForFolderA(&bi);
    if (!pidl)
        return 0;
    char path[MAX_PATH];
    int ok = SHGetPathFromIDListA(pidl, path) != 0;
    CoTaskMemFree(pidl);
    if (ok) {
        snprintf(out, out_sz, "%s", path);
        return 1;
    }
    return 0;
#elif defined(__APPLE__)
    FILE *p = popen("osascript -e 'POSIX path of (choose folder with prompt \"Select The Need for Speed (1995) folder or CD/DVD drive:\")' 2>/dev/null", "r");
    if (!p)
        return 0;
    if (fgets(out, (int)out_sz, p))
        trim_crlf(out);
    return pclose(p) == 0 && out[0] != 0;
#else
    if (cmd_exists("zenity"))
        return run_picker_cmd("zenity --file-selection --directory --title=\"Select The Need for Speed (1995) folder or CD/DVD drive\" 2>/dev/null", out, out_sz);
    if (cmd_exists("kdialog"))
        return run_picker_cmd("kdialog --getexistingdirectory . --title \"Select The Need for Speed (1995) folder or CD/DVD drive\" 2>/dev/null", out, out_sz);
    if (isatty(0)) {
        printf("\nEnter path to The Need for Speed (1995) folder, CD drive, or ISO/BIN/IMG file:\n> ");
        fflush(stdout);
        if (fgets(out, (int)out_sz, stdin)) {
            trim_crlf(out);
            return out[0] != 0;
        }
    }
    return 0;
#endif
}

static int pick_image_file(char *out, size_t out_sz)
{
    out[0] = 0;
#ifdef _WIN32
    char file_buf[MAX_PATH];
    memset(file_buf, 0, sizeof file_buf);
    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = "CD Images (*.iso;*.bin;*.img)\0*.iso;*.bin;*.img\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = sizeof file_buf;
    ofn.lpstrTitle = "Select The Need for Speed (1995) CD image";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameA(&ofn)) {
        snprintf(out, out_sz, "%s", file_buf);
        return 1;
    }
    return 0;
#elif defined(__APPLE__)
    FILE *p = popen("osascript -e 'POSIX path of (choose file with prompt \"Select The Need for Speed (1995) ISO/BIN/IMG image:\")' 2>/dev/null", "r");
    if (!p)
        return 0;
    if (fgets(out, (int)out_sz, p))
        trim_crlf(out);
    return pclose(p) == 0 && out[0] != 0;
#else
    if (cmd_exists("zenity"))
        return run_picker_cmd("zenity --file-selection --title=\"Select The Need for Speed (1995) CD image\" --file-filter=\"CD images | *.iso *.ISO *.bin *.BIN *.img *.IMG\" --file-filter=\"All files | *\" 2>/dev/null", out, out_sz);
    if (cmd_exists("kdialog"))
        return run_picker_cmd("kdialog --getopenfilename . \"*.iso *.ISO *.bin *.BIN *.img *.IMG | CD images\" --title \"Select The Need for Speed (1995) CD image\" 2>/dev/null", out, out_sz);
    if (isatty(0)) {
        printf("\nEnter path to The Need for Speed (1995) ISO/BIN/IMG image:\n> ");
        fflush(stdout);
        if (fgets(out, (int)out_sz, stdin)) {
            trim_crlf(out);
            return out[0] != 0;
        }
    }
    return 0;
#endif
}

#ifdef _WIN32
typedef struct {
    int done;
    int result;
    int return_btn;
    int escape_btn;
    int numbuttons;
    const SDL_MessageBoxButtonData *buttons;
    HBRUSH bg_brush;
} win_dlg_state;

static LRESULT CALLBACK win_setup_dlg_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    win_dlg_state *st = (win_dlg_state *)GetWindowLongPtrA(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_NCCREATE: {
        CREATESTRUCTA *cs = (CREATESTRUCTA *)lParam;
        SetWindowLongPtrA(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        return TRUE;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, GetSysColor(COLOR_WINDOWTEXT));
        return (LRESULT)(st && st->bg_brush ? st->bg_brush : GetSysColorBrush(COLOR_BTNFACE));
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (!st)
            break;
        if (id >= 100 && id < 100 + st->numbuttons) {
            st->result = st->buttons[id - 100].buttonid;
            st->done = 1;
            return 0;
        }
        if (id == IDOK) {
            st->result = st->return_btn;
            st->done = 1;
            return 0;
        }
        if (id == IDCANCEL) {
            st->result = st->escape_btn;
            st->done = 1;
            return 0;
        }
        break;
    }
    case WM_CLOSE:
        if (st) {
            st->result = st->escape_btn;
            st->done = 1;
        }
        return 0;
    default:
        break;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

static int show_setup_dialog(const char *title, const char *message,
                             const SDL_MessageBoxButtonData *buttons,
                             int numbuttons, int *out_button_id)
{
    static const char *kClassName = "ReNFS95SetupDlg";
    HINSTANCE hInst = GetModuleHandleA(NULL);
    WNDCLASSA wc;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = win_setup_dlg_proc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    wc.lpszClassName = kClassName;

    ATOM cls = RegisterClassA(&wc);
    int registered = (cls != 0);

    /* Prefer the system message font so text matches native Windows dialogs. */
    HFONT hFont = NULL;
    int owns_font = 0;
    NONCLIENTMETRICSA ncm;
    memset(&ncm, 0, sizeof ncm);
    ncm.cbSize = sizeof ncm;
    if (SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0)) {
        hFont = CreateFontIndirectA(&ncm.lfMessageFont);
        if (hFont)
            owns_font = 1;
    }
    if (!hFont)
        hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

    /* Measure button labels and message text using the chosen font. */
    HDC hdc = GetDC(NULL);
    HGDIOBJ old_font = NULL;
    if (hdc && hFont)
        old_font = SelectObject(hdc, hFont);

    int max_btn_text_w = 0;
    int max_btn_text_h = 0;
    int return_btn = (numbuttons > 0) ? buttons[0].buttonid : 0;
    int escape_btn = 0;
    for (int i = 0; i < numbuttons; i++) {
        if (buttons[i].flags & SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT)
            return_btn = buttons[i].buttonid;
        if (buttons[i].flags & SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT)
            escape_btn = buttons[i].buttonid;
        if (hdc && buttons[i].text) {
            SIZE sz = { 0, 0 };
            GetTextExtentPoint32A(hdc, buttons[i].text, (int)strlen(buttons[i].text), &sz);
            if (sz.cx > max_btn_text_w)
                max_btn_text_w = sz.cx;
            if (sz.cy > max_btn_text_h)
                max_btn_text_h = sz.cy;
        }
    }

    int btn_w = max_btn_text_w + 48;
    if (btn_w < 160)
        btn_w = 160;
    int btn_h = max_btn_text_h + 16;
    if (btn_h < 32)
        btn_h = 32;

    const int margin = 20;
    const int btn_gap = 12;
    const int msg_btn_gap = 20;

    int total_btns_w = numbuttons * btn_w + (numbuttons > 1 ? (numbuttons - 1) * btn_gap : 0);
    int content_w = (total_btns_w > 460) ? total_btns_w : 460;

    int msg_h = 80;
    if (hdc && message) {
        RECT calc = { 0, 0, content_w, 0 };
        DrawTextA(hdc, message, -1, &calc, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
        msg_h = calc.bottom - calc.top;
        if (msg_h < 40)
            msg_h = 40;
    }

    if (hdc && old_font)
        SelectObject(hdc, old_font);
    if (hdc)
        ReleaseDC(NULL, hdc);

    int client_w = content_w + margin * 2;
    int client_h = margin + msg_h + msg_btn_gap + btn_h + margin;

    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    DWORD ex_style = WS_EX_DLGMODALFRAME;
    RECT wr = { 0, 0, client_w, client_h };
    AdjustWindowRectEx(&wr, style, FALSE, ex_style);
    int win_w = wr.right - wr.left;
    int win_h = wr.bottom - wr.top;

    RECT wa;
    int x, y;
    if (SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0)) {
        x = wa.left + ((wa.right - wa.left) - win_w) / 2;
        y = wa.top + ((wa.bottom - wa.top) - win_h) / 2;
    } else {
        x = (GetSystemMetrics(SM_CXSCREEN) - win_w) / 2;
        y = (GetSystemMetrics(SM_CYSCREEN) - win_h) / 2;
    }

    win_dlg_state st;
    memset(&st, 0, sizeof st);
    st.result = escape_btn;
    st.return_btn = return_btn;
    st.escape_btn = escape_btn;
    st.numbuttons = numbuttons;
    st.buttons = buttons;
    st.bg_brush = GetSysColorBrush(COLOR_BTNFACE);

    HWND hwnd = CreateWindowExA(ex_style, kClassName, title, style,
                                x, y, win_w, win_h, NULL, NULL, hInst, &st);
    if (!hwnd) {
        if (owns_font)
            DeleteObject(hFont);
        if (registered)
            UnregisterClassA(kClassName, hInst);
        SDL_MessageBoxData mb;
        memset(&mb, 0, sizeof mb);
        mb.flags = SDL_MESSAGEBOX_INFORMATION;
        mb.title = title;
        mb.message = message;
        mb.numbuttons = numbuttons;
        mb.buttons = buttons;
        return SDL_ShowMessageBox(&mb, out_button_id);
    }

    HWND hStatic = CreateWindowExA(0, "STATIC", message,
                                   WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX,
                                   margin, margin, content_w, msg_h,
                                   hwnd, (HMENU)(INT_PTR)1, hInst, NULL);
    if (hStatic && hFont)
        SendMessageA(hStatic, WM_SETFONT, (WPARAM)hFont, FALSE);

    int btn_x = (client_w - total_btns_w) / 2;
    int btn_y = margin + msg_h + msg_btn_gap;
    HWND focus_btn = NULL;
    for (int i = 0; i < numbuttons; i++) {
        DWORD bstyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                       ((buttons[i].flags & SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT)
                            ? BS_DEFPUSHBUTTON
                            : BS_PUSHBUTTON);
        HWND hBtn = CreateWindowExA(0, "BUTTON", buttons[i].text, bstyle,
                                    btn_x + i * (btn_w + btn_gap), btn_y,
                                    btn_w, btn_h, hwnd,
                                    (HMENU)(INT_PTR)(100 + i), hInst, NULL);
        if (hBtn && hFont)
            SendMessageA(hBtn, WM_SETFONT, (WPARAM)hFont, FALSE);
        if (!focus_btn && (buttons[i].flags & SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT))
            focus_btn = hBtn;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    if (focus_btn)
        SetFocus(focus_btn);

    MSG msg;
    while (!st.done && GetMessageA(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageA(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }

    if (IsWindow(hwnd))
        DestroyWindow(hwnd);
    if (owns_font)
        DeleteObject(hFont);
    if (registered)
        UnregisterClassA(kClassName, hInst);

    if (out_button_id)
        *out_button_id = st.result;
    return 0;
}
#else
static int show_setup_dialog(const char *title, const char *message,
                             const SDL_MessageBoxButtonData *buttons,
                             int numbuttons, int *out_button_id)
{
    SDL_MessageBoxData mb;
    memset(&mb, 0, sizeof mb);
    mb.flags = SDL_MESSAGEBOX_INFORMATION;
    mb.title = title;
    mb.message = message;
    mb.numbuttons = numbuttons;
    mb.buttons = buttons;
    return SDL_ShowMessageBox(&mb, out_button_id);
}
#endif

int import_game_data(const char *dest_dir)
{
    if (!dest_dir || !*dest_dir)
        dest_dir = ".";

    /* 1. Check for a valid CD image already placed in dest_dir (or ./gamedata). */
    char iso_found[1024] = "";
    if (find_local_iso(dest_dir, iso_found, sizeof iso_found) ||
        (strcmp(dest_dir, "gamedata") != 0 && find_local_iso("gamedata", iso_found, sizeof iso_found))) {
        if (!has_gui_picker()) {
            /* Handheld / PortMaster: automatically extract the image found in gamedata/ */
            fprintf(stderr, "renfs95: found disc image %s, extracting to %s\n", iso_found, dest_dir);
            return import_from_iso(iso_found, dest_dir);
        }
        char msg[1400];
        snprintf(msg, sizeof msg,
                 "A Need for Speed (1995) disc image was found:\n\n%s\n\n"
                 "Extract the game files from it into this folder now?",
                 iso_found);
        static const SDL_MessageBoxButtonData buttons[] = {
            { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Extract Now" },
            { 0, 2, "Choose Other Source" },
            { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel" },
        };
        int btn = 0;
        if (show_setup_dialog("ReNFS95 - First-Time Setup", msg, buttons, 3, &btn) == 0) {
            if (btn == 1)
                return import_from_iso(iso_found, dest_dir);
            if (btn == 0)
                return 0;
        }
    }

    /* 2. No local image extracted: prompt the user to choose a folder/drive or image. */
    if (!has_gui_picker()) {
#ifndef _WIN32
        if (isatty(0)) {
            char chosen[1024];
            if (pick_folder(chosen, sizeof chosen))
                return import_from_path(chosen, dest_dir);
            return 0;
        }
#endif
        files_error("Game files not found.\n\n"
                    "Copy TNFS.EXE, FRONTEND/, GAMEDATA/, and SIMDATA/ from your own "
                    "The Need for Speed (1995) CD (or place a .iso/.bin/.img disc image) "
                    "into this folder (or gamedata/), then launch ReNFS95 again.");
        return 0;
    }

    static const SDL_MessageBoxButtonData buttons[] = {
        { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Folder / CD Drive" },
        { 0, 2, "ISO / BIN Image" },
        { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel" },
    };
    const char *msg =
        "The Need for Speed (1995) game files were not found.\n\n"
        "ReNFS95 does not include any original game data.\n"
        "Choose your original game folder, CD/DVD drive, or disc image (.iso/.bin/.img)\n"
        "to copy the required files (TNFS.EXE, FRONTEND, GAMEDATA, SIMDATA) into this folder.";

    int choice = 0;
    if (show_setup_dialog("ReNFS95 - First-Time Setup", msg, buttons, 3, &choice) != 0 || choice == 0)
        return 0;

    char selected[1024] = "";
    int picked = (choice == 1) ? pick_folder(selected, sizeof selected)
                               : pick_image_file(selected, sizeof selected);
    if (!picked || !selected[0])
        return 0;

    return import_from_path(selected, dest_dir);
}

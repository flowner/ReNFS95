/* The screen, the clock and the keys: what the game had from the VGA card, the PC's
   timer and the keyboard. */
#ifndef RENFS_VIDEO_H
#define RENFS_VIDEO_H

#include <stddef.h>

#define FB_MAX_W 640
#define FB_MAX_H 480

extern unsigned char g_fb[FB_MAX_W * FB_MAX_H];  /* palette numbers, g_fb_w a row */
extern int g_fb_w, g_fb_h;
extern int g_quit;                                /* the window was closed */

int video_init(const char *shot, int shot_frames);
void video_done(void);
/* initgraphics: 640x480 (the front end), 320x200 (a race in low detail), 320x240 (the
   movies, VGA mode X) */
void video_mode(int w, int h);
/* window / display resolution (the port's own: Default 0x0 plus native SDL display modes and 4:3 presets;
   w == 0, h == 0 selects the original game resolution behavior with no hi-res rescaling) */
typedef struct {
    int w, h;
    int is_4_3;
    int native_mode; /* 1 if advertised by SDL display modes */
} video_res;
int video_list_resolutions(video_res *out, int max);
void video_get_resolution(int *w, int *h, int *fullscreen);
void video_set_resolution(int w, int h, int fullscreen);
/* hi-res 3D race view / widescreen compositing (the port's "apply resolution to game" & "extend screen") */
void video_hires_set(int rs, int log_w, int enable);
void video_hires_set_sides(int y0, int y1);
void video_hires_set_dash(const unsigned char *left, int pad_l, const unsigned char *right, int pad_r);
void video_hires_set_mirror(const unsigned char *pix, int w, int h, int x0, int y0, int rs);
int video_hires_active(void);
int video_hires_scale(void);
int video_hires_log_w(void);
unsigned char *video_hires_fb(void);
unsigned char *video_hires_mask(void);
void video_hires_clear_mask(void);
/* setpalette 0x84080: colours first.. from an 8-bit palette; the card keeps 6 bits */
void video_palette(const unsigned char *pal, int first, int count);
/* the palette read back from the card (0x98aec): its 6 bits widened, v << 2 | v >> 4 */
void video_get_palette(unsigned char *pal, int first, int count);
/* the palette as last given, 8 bits a channel (what nearestcolour 0x80c80 searches) */
const unsigned char *video_palette8(void);
/* wait for the next vertical retrace (0xba9c2): the frame is shown then */
void video_retrace(void);

/* the system clock, 100 a second (the game's timer, NOTES §4.3) */
unsigned clock_ticks(void);
/* the same clock between its ticks (the port's: a frame drawn between race steps) */
double clock_fine(void);
unsigned long timer_counter(void);           /* 0xed0fc, the timer's free count */
void timer_counter_set(unsigned long v);
/* settimeout 0x8136b / timedout 0x81389: a wait of n hundredths */
void settimeout(unsigned n);
int timedout(void);

/* the next key pressed, as the front end reads them (0x727a0): 0x1b Esc, 0x0d Enter,
   0x20 space, letters and digits as they are; 0 if none */
int key_get(void);

/* the next key pressed, by its PC scan code (set 1), whatever the keyboard's layout;
   0 if none */
int scan_get(void);

/* the keyboard's state (0x84742): is the key of that PC scan code (set 1) held? */
int key_down(int scan);

/* the mouse (0x848af): its place in the 640x480 picture; the buttons held (1 left,
   2 right) */
int mouse_read(int *x, int *y);
/* 0x84885: the mouse kept inside x0..x1, y0..y1 (the whole screen: 0, 0, 640, 480) */
void mouse_limits(int x0, int y0, int x1, int y1);
/* mouse_set 0x71ad4: the mouse put there */
void mouse_place(int x, int y);
/* the mouse driven by its movement (on: a race steered with it), not its place */
void mouse_relative(int on);
/* the pointer's picture (palette numbers, 255 see-through), drawn over the screen at
   the mouse while shown */
void mouse_pointer(const unsigned char *pixels, int w, int h);
void mouse_show(int on);
void mouse_hide_os(int hide);

/* the joystick as the PC's game port gave it (EA's 0x94fa8): the four axes' counts
   (0..511: the stick's middle 256; the third axis a brake pedal, the fourth a throttle,
   at rest 511, pressed 0; 0 an axis it lacks), the buttons held (1, 2, 4, 8); returns
   the axes it has (bits 0..3), 0 without a joystick */
int joy_device(int count[4], int *buttons);
/* the SDL_Joystick read there (a pad's own), 0 none or a test's; for the force feedback */
void *joy_sdl(void);

/* Custom gamepad/joystick binding encoding (stored in renfs.cfg) */
#define JB_NONE 0
#define JB_BTN(b) (0x100 + (b))
#define JB_AXIS_NEG(a) (0x200 + ((a) * 2))
#define JB_AXIS_POS(a) (0x200 + ((a) * 2) + 1)
#define JB_HAT(d) (0x300 + (d))  /* d: 0=Up, 1=Down, 2=Left, 3=Right */
#define JB_IS_BTN(v) ((v) >= 0x100 && (v) < 0x200)
#define JB_IS_AXIS(v) ((v) >= 0x200 && (v) < 0x300)
#define JB_IS_HAT(v) ((v) >= 0x300 && (v) < 0x400)

enum { JB_STD_A, JB_STD_B, JB_STD_X, JB_STD_Y, JB_STD_R1, JB_STD_L1, JB_STD_BACK };

int joy_is_pad(void);
int joy_bind_value(int bind);
int joy_capture_baseline(int base[16], int *n_axes);
int joy_any_input(const int base[16], int n_axes);
int joy_poll_bind(const int base[16], int n_axes, int *cancelled);
const char *joy_bind_name(int bind, char *buf, size_t n);
int joy_std_bind(int std_btn);

/* called at every retrace (the music is fed from it) */
extern void (*g_retrace_hook)(void);

#endif

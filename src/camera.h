/* The race's camera (camera_update 0x136b0, NOTES §4.7): where the frame is seen from,
   once a race step. The driver's eyes (modes 0 and 1), the cameras outside (2 .. 13; 6
   and 7 from the rival's car and the police car), the crash's view (13) and the way back
   into the car (10, 11). */
#ifndef RENFS_CAMERA_H
#define RENFS_CAMERA_H

#include "view.h"

/* 1995 TNFS.EXE camera settings: 11 modes, 0x48 bytes each at 0xf8cf8 */
typedef struct {
    int kind;                  /* +0x00: 0 cockpit, 1 outside */
    vec3 eye;                  /* +0x04: eye offset from car */
    int ahead;                 /* +0x10: distance ahead along road to look at */
    int follow;                /* +0x14: 0 none, 1 across*1.5, 2 across*0.5 */
    int key_held;              /* +0x18: next mode when not racing / watching other car */
    int key_player;            /* +0x1c: next mode when racing player's car */
    int fill20;                /* +0x20: unused in 1995 */
    int shift;                 /* +0x24: ease step (target - eye) >> shift */
    int mirror;                /* +0x28: rear-view mirror drawn */
    int frames;                /* +0x2c: transition frames (0 = instant) */
    int next;                  /* +0x30: mode after transition ends (-1 none) */
    int eye_end;               /* +0x34: transition ends once eye.z >= eye_end */
    vec3 eye2;                 /* +0x38: starting eye on leaving cockpit / mode 7 */
    int use_eye2;              /* +0x44: use eye2 when non-zero */
} camera_mode;

#define CAMERA_MODES 11

extern camera_mode g_cam_modes[CAMERA_MODES];
extern int g_cam_pitch_bias;   /* 0x12ba20: the dashboard's (0 so far) */
extern int g_keep_dash;        /* 1: keep dashboard view when crashing/turning */
extern int g_cam_look_first;   /* 0xe8f68: the rival or the police may be looked at next
                                  by the view key (-1: not yet read from the image) */

/* the settings as the program has them, the driver's eye height the car's (its spec's
   +0x36c: modes 0 and 10, 0x147b2) */
void camera_init(int eye_height);
/* the camera on car c in mode `mode` (camera_set_car 0x13530 / 0x13450) */
void camera_set_car(race_camera *cam, const race_car *c, int mode);
/* the camera this step (0x136b0) */
void camera_update(race_camera *cam);
/* build an in-car driver-seat camera from cam->car for rear-view mirror rendering */
void camera_car_mirror(const race_camera *cam, race_camera *out);
/* the mode's settings taken up again (0x14b00) */
void camera_set_mode(race_camera *cam, int mode);
/* camera_next 0x1494c: the view key: the next mode for the car watched, by the modes'
   tables; while the race is not running, a car close ahead of or behind the player and
   the police close behind are looked at first (after mode 5) */
void camera_next(race_camera *cam);
/* 0x50428: the nearest police car in a chase (its bits) between lo (not) and hi nodes
   behind the player's car */
const race_car *camera_nearest_police(int lo, int hi);
int camera_police_close(int lo, int hi);
/* 0x50478: the other racer (not a traffic car) between lo (not) and hi nodes behind */
int camera_rival_close(int lo, int hi);
/* camera_check_mode 0x6324c, every step before the update: the camera outside (13)
   while the car watched is not upright along the road, and for a second after; then
   back into the mode wanted, through 10 or 11 for the driver's */
void camera_check(race_camera *cam, const race_car *watched);
/* a shake: the wave's step `phase` (0xec28c) times the amount, / 16 (0x3e900) */
int shake_wave(int amount, int phase);

#endif

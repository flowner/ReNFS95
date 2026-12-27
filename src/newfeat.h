/* The port's own "New Features" submenu, entered from Options (or the race menu's
   Game Options) after Load / Save. */
#ifndef RENFS_NEWFEAT_H
#define RENFS_NEWFEAT_H

#include "fsh.h"

/* in_race: 0 from main Options (OPTION/), 1 from race menu (CHECK/). */
int fe_new_features(int in_race);

/* Reconstruct a 640x480 Road & Track menu background without baked-in row labels,
   mapped into base_pal (256x3 RGB). keep_title != 0 preserves the top-left section
   title from base (e.g. "OPTIONS"). */
void fe_build_clean_bg(unsigned char out[640 * 480], const fsh_file *base,
                       const unsigned char base_pal[768], int in_race, int keep_title);

#endif

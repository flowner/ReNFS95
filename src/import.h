/* First-run game data importer: copies TNFS.EXE, FRONTEND, GAMEDATA, SIMDATA
   from a folder, CD/DVD drive, or ISO/BIN/IMG disc image into dest_dir. */
#ifndef RENFS_IMPORT_H
#define RENFS_IMPORT_H

/* Import from a known folder/drive or ISO/BIN/IMG file path into dest_dir.
   Returns 1 on success, 0 on failure or cancellation. */
int import_from_path(const char *src_path, const char *dest_dir);

/* Interactive first-run setup: auto-detects a CD image in dest_dir, or asks
   the user to pick a folder/CD drive or ISO/BIN/IMG image and imports into dest_dir.
   Returns 1 on success, 0 on cancellation or failure. */
int import_game_data(const char *dest_dir);

#endif

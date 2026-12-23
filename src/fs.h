#ifndef FS_H
#define FS_H
#include <stdio.h>
#include <stddef.h>
FILE *ci_fopen(const char *path, const char *mode);   /* fopen that matches every path component without regard to case;
                                                         paths below the game root are also served out of a zip when the game came in one */
/* Find the player's game: `dir` holds akuji.exe (or a folder that does), or a zip with it (also a zip inside the zip, as the
 * original download is packed). On success root is the path to hand to the rest of the program; returns 0. */
int  fs_open_game(const char *dir, char *root, size_t cap);
void fs_set_save_dir(const char *dir);                /* where save.dat goes (default: <game>/data) */
const char *fs_save_path(const char *gamedir);
const char *fs_file_path(const char *name, const char *gamedir);   /* a file next to the save (settings.txt) */
#endif

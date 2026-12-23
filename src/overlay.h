#ifndef OVERLAY_H
#define OVERLAY_H
#include <stdint.h>
#include "gfx.h"
/* English overlay: our own record of the English text/graphics (credit: Do-jin Nyuu), applied in memory to the player's Japanese
 * game files at start-up. Nothing on disk is changed. A folder that is already English is detected and left alone. */
extern const char *G_ovl_path;
int  ovl_load(const char *path);                 /* 0 = loaded */
int  ovl_apply_exe(void);                        /* after vm_load_exe: 1 = patched, 0 = nothing to do/mismatch */
const char *ovl_tk(int no, long *len);           /* replacement text for data/tkNNN.dat or NULL */
void ovl_fix_image(const char *name, Image *im); /* called for each decoded image */
const char *ovl_status(void);
int  ovl_can_japanese(void);                     /* the player's files are the Japanese originals, so the game can be shown in Japanese too */
int  ovl_is_english(void);
void ovl_select(int english);
#endif

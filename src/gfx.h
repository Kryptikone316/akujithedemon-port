/* Akuji port: image store (QDA/BMP) and RGB565 software drawing */
#ifndef GFX_H
#define GFX_H
#include <stdint.h>
#include <stddef.h>
#include "fs.h"

typedef struct { int w, h; uint16_t *px; } Image;   /* RGB565 */

int  qda_open(const char *path);                       /* 0 = ok */
void qda_close(void);
void qda_reload(void);                                 /* re-decode loaded pictures (language switch) */
Image *qda_image(const char *name);                    /* case-insensitive; cached; NULL if missing */

extern uint16_t gfx_fb[320 * 240] __attribute__((aligned(8)));
void gfx_clear(uint16_t c);
void gfx_dim(int x, int y, int w, int h, int keep);
void gfx_fillrect(int x, int y, int w, int h, uint16_t c);
/* blit sub-rect of src to (dx,dy); colorkey: skip pixels == 0 (black) when key != 0; clips to the screen */
void gfx_blit(const Image *src, int sx, int sy, int sw, int sh, int dx, int dy, int key);
int  gfx_save_ppm(const char *path);

static inline uint16_t rgb565(int r, int g, int b) { return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)); }
#endif

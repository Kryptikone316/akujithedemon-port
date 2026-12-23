/* Akuji port: TrueType text with a 1 px outline (the original's FUN_00451004: four offset draws in the outline colour, then the text) */
#define STB_TRUETYPE_IMPLEMENTATION
#include "third_party/stb_truetype.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "font.h"
#include "gfx.h"

static stbtt_fontinfo FI; static unsigned char *FB; static float FS; static int ASC;
#define PX 13

typedef struct { unsigned char *bm; int w, h, xo, yo, adv; } Glyph;
static Glyph GC[128];

int font_init(const char *path)
{
    FILE *f = fopen(path, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    FB = malloc(n); if (fread(FB, 1, n, f) != (size_t)n) { fclose(f); free(FB); FB = NULL; return -1; }
    fclose(f);
    if (!stbtt_InitFont(&FI, FB, 0)) { free(FB); FB = NULL; return -1; }
    FS = stbtt_ScaleForMappingEmToPixels(&FI, PX);
    int a, d, g; stbtt_GetFontVMetrics(&FI, &a, &d, &g);
    ASC = (int)(a * FS + 0.5f) + 1;
    return 0;
}

static Glyph *glyph(int c)
{
    if (c < 32 || c > 126) c = '?';
    Glyph *g = &GC[c];
    if (!g->bm && !g->adv) {
        int adv, lsb; stbtt_GetCodepointHMetrics(&FI, c, &adv, &lsb);
        g->adv = (int)(adv * FS + 0.5f); if (!g->adv) g->adv = 1;
        g->bm = stbtt_GetCodepointBitmap(&FI, FS, FS, c, &g->w, &g->h, &g->xo, &g->yo);
    }
    return g;
}

int ttf_width(const char *s) { int w = 0; if (!FB) return 0; for (; *s; s++) w += glyph((unsigned char)*s)->adv; return w; }

static void draw_run(int x, int y, const char *s, uint16_t col)
{
    int cr = (col >> 11) << 3, cg = ((col >> 5) & 63) << 2, cb = (col & 31) << 3;
    for (; *s; s++) {
        Glyph *g = glyph((unsigned char)*s);
        for (int j = 0; j < g->h; j++) {
            int yy = y + ASC + g->yo + j; if (yy < 0 || yy >= 240) continue;
            for (int i = 0; i < g->w; i++) {
                int xx = x + g->xo + i; if (xx < 0 || xx >= 320) continue;
                int a = g->bm[j * g->w + i]; if (!a) continue;
                uint16_t d = gfx_fb[yy * 320 + xx];
                int dr = (d >> 11) << 3, dg = ((d >> 5) & 63) << 2, db = (d & 31) << 3;
                gfx_fb[yy * 320 + xx] = rgb565(dr + (cr - dr) * a / 255, dg + (cg - dg) * a / 255, db + (cb - db) * a / 255);
            }
        }
        x += g->adv;
    }
}

void ttf_text(int x, int y, const char *s, uint16_t fill, uint16_t outline)
{
    if (!FB || !s || !*s) return;
    draw_run(x - 1, y, s, outline); draw_run(x + 1, y, s, outline);
    draw_run(x, y - 1, s, outline); draw_run(x, y + 1, s, outline);
    draw_run(x, y, s, fill);
}

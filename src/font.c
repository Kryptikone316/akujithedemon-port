/* Akuji port: TrueType text with a 1 px outline (the original's FUN_00451004: four offset draws in the outline colour, then the text) */
#define STB_TRUETYPE_IMPLEMENTATION
/* floor/ceil of the rasteriser by integer truncation: the SF3500's libm floorf/ceilf give a rare wrong answer (see notes); (int) is a hardware conversion */
static inline int akuji_ifloor(double x) { int i = (int)x; return (double)i > x ? i - 1 : i; }
static inline int akuji_iceil(double x)  { int i = (int)x; return (double)i < x ? i + 1 : i; }
#define STBTT_ifloor(x) akuji_ifloor(x)
#define STBTT_iceil(x)  akuji_iceil(x)
#include "third_party/stb_truetype.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "font.h"
#include "gfx.h"

static stbtt_fontinfo FI; static unsigned char *FB; static float FS; static int ASC;
#define PX 13

typedef struct { unsigned char *bm; int w, h, xo, yo, adv, cp; } Glyph;
#define GT_N 4096
static Glyph GT[GT_N]; static int font_retries;

/* next code point of a UTF-8 string (advances *p); bad bytes come out as '?' */
int utf8_next(const char **p)
{
    const unsigned char *s = (const unsigned char *)*p; int c = *s;
    if (!c) return 0;
    int n = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
    if (n < 0) { *p += 1; return '?'; }
    int cp = n == 0 ? c : n == 1 ? c & 31 : n == 2 ? c & 15 : c & 7;
    for (int i = 1; i <= n; i++) { if ((s[i] & 0xc0) != 0x80) { *p += i; return '?'; } cp = cp << 6 | (s[i] & 63); }
    *p += n + 1; return cp;
}
int utf8_put(char *out, int cp)
{
    if (cp < 0x80) { out[0] = (char)cp; return 1; }
    if (cp < 0x800) { out[0] = (char)(0xc0 | cp >> 6); out[1] = (char)(0x80 | (cp & 63)); return 2; }
    if (cp < 0x10000) { out[0] = (char)(0xe0 | cp >> 12); out[1] = (char)(0x80 | ((cp >> 6) & 63)); out[2] = (char)(0x80 | (cp & 63)); return 3; }
    out[0] = (char)(0xf0 | cp >> 18); out[1] = (char)(0x80 | ((cp >> 12) & 63)); out[2] = (char)(0x80 | ((cp >> 6) & 63)); out[3] = (char)(0x80 | (cp & 63)); return 4;
}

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
    font_warm(); if (font_retries) fprintf(stderr, "font: %d glyph render(s) repeated\n", font_retries);
    return 0;
}

/* This handheld's CPU now and then returns a wrong float result (see the SF3500 notes), and a glyph is rasterised once and kept for
 * good: one bad render would leave a letter missing for the whole run (seen: the R of "README"). So each glyph is rendered
 * until two renders agree, and an empty render of a letter that has ink is never accepted. */
/* a second font (Chinese/Japanese letters) fills in what the main font does not have */
static stbtt_fontinfo FI2[2]; static unsigned char *FB2[2]; static float FS2[2]; static int cjk_pref;   /* slot 0 Chinese, 1 Japanese */
static const float SQF[4] = {1.0f, 0.88f, 0.78f, 0.68f};   /* horizontal squeeze steps, for a line that is a little too long */
static int SQ;
int ttf_small;                      /* menu text: 11 px instead of 13, about the height of the game's own letters */
#define SMALLF 0.85f
int ttf_bold;                       /* menu text: every stroke one pixel wider, so it reads on a busy picture */
static stbtt_fontinfo *font_for(int cp, float *scale)
{
    float k = ttf_small ? SMALLF : 1.0f;
    if (stbtt_FindGlyphIndex(&FI, cp)) { *scale = FS * k; return &FI; }
    for (int q = 0; q < 2; q++) { int s = q ? 1 - cjk_pref : cjk_pref; if (FB2[s] && stbtt_FindGlyphIndex(&FI2[s], cp)) { *scale = FS2[s] * (ttf_small ? 0.92f : 1.0f); return &FI2[s]; } }
    return NULL;
}
static void render_glyph(int cp, Glyph *g)
{
    memset(g, 0, sizeof *g);
    float sc; stbtt_fontinfo *fi = font_for(cp, &sc); if (!fi) return;
    int gi = stbtt_FindGlyphIndex(fi, cp);
    g->bm = stbtt_GetGlyphBitmap(fi, sc * SQF[SQ], sc, gi, &g->w, &g->h, &g->xo, &g->yo);
    if (ttf_bold && g->bm && g->w > 0 && g->h > 0) {
        int nw = g->w + 1; unsigned char *nb = calloc((size_t)nw * g->h, 1);
        for (int j = 0; j < g->h; j++) for (int i = 0; i < nw; i++) {
            int a = i < g->w ? g->bm[j * g->w + i] : 0, b = i > 0 ? g->bm[j * g->w + i - 1] : 0; nb[j * nw + i] = (unsigned char)(a > b ? a : b);
        }
        stbtt_FreeBitmap(g->bm, NULL); g->bm = nb; g->w = nw;
    }
}
static int same_glyph(const Glyph *a, const Glyph *b)
{
    if (a->w != b->w || a->h != b->h || a->xo != b->xo || a->yo != b->yo) return 0;
    return !a->w || !a->h || !memcmp(a->bm, b->bm, (size_t)a->w * a->h);
}
static void free_glyph(Glyph *g) { if (g->bm) stbtt_FreeBitmap(g->bm, NULL); g->bm = NULL; }

static Glyph *glyph(int cp)
{
    if (cp < 32 || cp == 0x7f) cp = '?';
    float sc; stbtt_fontinfo *fi = font_for(cp, &sc);
    if (!fi) { if (cp == '?') return &GT[0]; return glyph('?'); }                  /* no such letter in any font */
    int key = cp | SQ << 24 | cjk_pref << 27 | ttf_bold << 28 | ttf_small << 29;
    unsigned h = (unsigned)key * 2654435761u >> 20 & (GT_N - 1);
    for (int n = 0; n < GT_N; n++, h = (h + 1) & (GT_N - 1)) {
        Glyph *g = &GT[h];
        if (g->cp == key) return g;
        if (g->cp) continue;
        int gi = stbtt_FindGlyphIndex(fi, cp);
        int adv, lsb; stbtt_GetGlyphHMetrics(fi, gi, &adv, &lsb);
        int ink = cp != ' ' && cp != 0xa0 && cp != 0x3000;
        Glyph a, b; render_glyph(cp, &a);
        for (int tries = 0; tries < 8; tries++) {
            render_glyph(cp, &b);
            if (same_glyph(&a, &b) && (!ink || (a.w > 0 && a.h > 0))) { free_glyph(&b); break; }
            font_retries++; fprintf(stderr, "font: glyph U+%04X rendered differently (try %d)\n", cp, tries + 1); if (getenv("AKUJI_FONTDEBUG")) fprintf(stderr, "  a %dx%d+%d+%d  b %dx%d+%d+%d  small %d bold %d sq %d\n", a.w, a.h, a.xo, a.yo, b.w, b.h, b.xo, b.yo, ttf_small, ttf_bold, SQ);
            free_glyph(&a); a = b;                     /* keep the newest render and compare it with the next */
        }
        *g = a; g->cp = key; g->adv = (int)(adv * sc * SQF[SQ] + 0.5f) + (ttf_bold ? 1 : 0); if (!g->adv) g->adv = 1;
        return g;
    }
    return &GT[0];
}

static int cjk_font[2];
int font_has_cjk(int slot) { return cjk_font[slot & 1]; }
void font_cjk_prefer(int slot) { cjk_pref = slot & 1; }
int font_init_cjk(const char *path, int slot)
{
    slot &= 1;
    FILE *f = fopen(path, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) { fclose(f); free(b); return -1; }
    fclose(f);
    if (!stbtt_InitFont(&FI2[slot], b, 0)) { free(b); return -1; }
    FB2[slot] = b; FS2[slot] = stbtt_ScaleForMappingEmToPixels(&FI2[slot], PX);
    cjk_font[slot] = 1; return 0;
}
void font_warm(void) { for (int c = 32; c < 127; c++) glyph(c); }   /* render the plain alphabet up front, so any retry shows in the log */

int ttf_width(const char *s) { int w = 0; if (!FB) return 0; for (int c; (c = utf8_next(&s)); ) w += glyph(c)->adv; return w; }

static void draw_run(int x, int y, const char *s, uint16_t col)
{
    int cr = (col >> 11) << 3, cg = ((col >> 5) & 63) << 2, cb = (col & 31) << 3;
    for (int c; (c = utf8_next(&s)); ) {
        Glyph *g = glyph(c);
        for (int j = 0; j < g->h; j++) {
            int yy = y + (ttf_small ? ((ASC - 1) * 85 + 50) / 100 + 1 : ASC) + g->yo + j; if (yy < 0 || yy >= 240) continue;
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

/* a line that is a little too long for its place is squeezed sideways instead of running out of it */
void ttf_text_fit(int x, int y, const char *s, uint16_t fill, uint16_t outline, int maxw)
{
    if (!FB || !s || !*s) return;
    int q = 0; SQ = 0;
    while (q < 3 && ttf_width(s) > maxw) { q++; SQ = q; }
    ttf_text(x, y, s, fill, outline);
    SQ = 0;
}
int ttf_width_fit(const char *s, int maxw) { int q = 0, w; SQ = 0; while ((w = ttf_width(s)) > maxw && q < 3) { q++; SQ = q; } SQ = 0; return w; }

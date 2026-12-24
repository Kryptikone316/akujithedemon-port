#include "gfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "overlay.h"

uint16_t gfx_fb[320 * 240] __attribute__((aligned(8)));

static uint8_t *qda_data; static size_t qda_len;
typedef struct { char name[0x100]; uint32_t off, size; Image img; int loaded; } Ent;
static Ent ents[64]; static int nents;

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

int qda_open(const char *path)
{
    FILE *f = ci_fopen(path, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); qda_len = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
    qda_data = malloc(qda_len);
    if (!qda_data || fread(qda_data, 1, qda_len, f) != qda_len) { fclose(f); return -1; }
    fclose(f);
    if (qda_len < 0x100 || memcmp(qda_data + 4, "QDA0", 4)) return -2;
    nents = 0;
    for (int i = 0; i < 64; i++) {
        size_t o = 0x100 + (size_t)i * 0x10c;
        if (o + 0x10c > qda_len) break;
        uint32_t off = rd32(qda_data + o), size = rd32(qda_data + o + 4);
        const char *nm = (const char *)qda_data + o + 12;
        if (!nm[0] || (size_t)off + size > qda_len) break;
        strncpy(ents[nents].name, nm, 0xff); ents[nents].off = off; ents[nents].size = size; ents[nents].loaded = 0;
        nents++;
    }
    return nents ? 0 : -3;
}

void qda_close(void) { free(qda_data); qda_data = NULL; }

static int decode_bmp(const uint8_t *b, size_t n, Image *out)
{
    if (n < 54 || b[0] != 'B' || b[1] != 'M') return -1;
    uint32_t doff = rd32(b + 10); int w = (int)rd32(b + 18), h = (int)rd32(b + 22), bpp = b[28] | b[29] << 8;
    if (bpp != 24 || rd32(b + 30) != 0) return -2;
    int flip = 1; if (h < 0) { h = -h; flip = 0; }
    int stride = (w * 3 + 3) & ~3;
    if ((size_t)doff + (size_t)stride * h > n) return -3;
    out->w = w; out->h = h; out->px = malloc((size_t)w * h * 2);
    for (int y = 0; y < h; y++) {
        const uint8_t *row = b + doff + (size_t)stride * (flip ? h - 1 - y : y);
        for (int x = 0; x < w; x++) out->px[y * w + x] = rgb565(row[x * 3 + 2], row[x * 3 + 1], row[x * 3]);
    }
    return 0;
}

Image *qda_image(const char *name)
{
    for (int i = 0; i < nents; i++) if (!strcasecmp(ents[i].name, name)) {
        if (!ents[i].loaded) { if (decode_bmp(qda_data + ents[i].off, ents[i].size, &ents[i].img)) return NULL; ents[i].loaded = 1; ovl_fix_image(ents[i].name, &ents[i].img); }
        return &ents[i].img;
    }
    return NULL;
}

/* decode every loaded picture again (after the overlay was switched); the Image structs stay where they are, so pointers held elsewhere remain valid */
void qda_reload(void)
{
    for (int i = 0; i < nents; i++) if (ents[i].loaded) {
        uint16_t *old = ents[i].img.px;
        Image n;
        if (decode_bmp(qda_data + ents[i].off, ents[i].size, &n)) continue;
        if (n.w == ents[i].img.w && n.h == ents[i].img.h) { memcpy(old, n.px, (size_t)n.w * n.h * 2); free(n.px); }
        else { ents[i].img = n; free(old); }
        ovl_fix_image(ents[i].name, &ents[i].img);
    }
}

void gfx_clear(uint16_t c) { for (int i = 0; i < 320 * 240; i++) gfx_fb[i] = c; }

void gfx_fillrect(int x, int y, int w, int h, uint16_t c)
{
    for (int j = y; j < y + h; j++) { if (j < 0 || j >= 240) continue;
        for (int i = x; i < x + w; i++) if (i >= 0 && i < 320) gfx_fb[j * 320 + i] = c; }
}

void gfx_blit(const Image *s, int sx, int sy, int sw, int sh, int dx, int dy, int key)
{
    for (int y = 0; y < sh; y++) {
        int yy = dy + y; if (yy < 0 || yy >= 240) continue;
        for (int x = 0; x < sw; x++) {
            int xx = dx + x; if (xx < 0 || xx >= 320) continue;
            uint16_t p = s->px[(sy + y) * s->w + sx + x];
            if (key && p == 0) continue;
            gfx_fb[yy * 320 + xx] = p;
        }
    }
}

int gfx_save_ppm(const char *path)
{
    FILE *f = fopen(path, "wb"); if (!f) return -1;
    fprintf(f, "P6\n320 240\n255\n");
    for (int i = 0; i < 320 * 240; i++) {
        uint16_t p = gfx_fb[i]; int r = p >> 11, g = (p >> 5) & 63, b = p & 31;
        fputc(r << 3 | r >> 2, f); fputc(g << 2 | g >> 4, f); fputc(b << 3 | b >> 2, f);
    }
    fclose(f); return 0;
}

/* darken a rectangle of the frame (keep = how much of each colour stays, out of 256) */
void gfx_dim(int x, int y, int w, int h, int keep)
{
    for (int j = y < 0 ? 0 : y; j < y + h && j < 240; j++) for (int i = x < 0 ? 0 : x; i < x + w && i < 320; i++) {
        uint16_t p = gfx_fb[j * 320 + i];
        int r = (p >> 11) * keep >> 8, gg = ((p >> 5) & 63) * keep >> 8, b = (p & 31) * keep >> 8;
        gfx_fb[j * 320 + i] = (uint16_t)(r << 11 | gg << 5 | b);
    }
}

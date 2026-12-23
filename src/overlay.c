/* Akuji port: English overlay (see overlay.h). File format written by tools/mkoverlay.py. */
#include "overlay.h"
#include "vm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *G_ovl_path;
static uint8_t *ovl; static size_t ovl_len;
static int active, orig_jp, selected_en;                                  /* exe was Japanese and has been patched: texts and graphics follow */
static const char *status = "no overlay";
static uint32_t crc_tab[256];

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t crc32_16(const uint16_t *px, size_t n)
{
    if (!crc_tab[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; crc_tab[i] = c; }
    uint32_t c = 0xffffffffu;
    for (size_t i = 0; i < n; i++) { c = crc_tab[(c ^ (px[i] & 0xff)) & 0xff] ^ (c >> 8); c = crc_tab[(c ^ (px[i] >> 8)) & 0xff] ^ (c >> 8); }
    return ~c;
}

int ovl_load(const char *path)
{
    if (!path) return -1;
    FILE *f = ci_fopen(path, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); ovl_len = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
    ovl = malloc(ovl_len);
    if (!ovl || fread(ovl, 1, ovl_len, f) != ovl_len) { fclose(f); free(ovl); ovl = NULL; return -1; }
    fclose(f);
    if (ovl_len < 12 || memcmp(ovl, "AKOV", 4) || rd32(ovl + 4) != 1) { free(ovl); ovl = NULL; return -2; }
    return 0;
}

/* section walkers: each returns a pointer to the section start and fills the record count */
static const uint8_t *sec_tk(uint32_t *cnt)
{
    const uint8_t *p = ovl + 8; uint32_t n = rd32(p); p += 4;
    for (uint32_t i = 0; i < n; i++) p += 8 + 2 * rd32(p + 4);          /* patches: va, len, jp[len], en[len] */
    *cnt = rd32(p); return p + 4;
}
static const uint8_t *sec_img(uint32_t *cnt)
{
    uint32_t n; const uint8_t *p = sec_tk(&n);
    for (uint32_t i = 0; i < n; i++) p += 8 + rd32(p + 4);
    *cnt = rd32(p); return p + 4;
}

int ovl_apply_exe(void)
{
    active = 0;
    if (!ovl) { status = "no English overlay loaded"; return 0; }
    const uint8_t *p = ovl + 8; uint32_t n = rd32(p); p += 4;
    uint32_t jp = 0, en = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t va = rd32(p), l = rd32(p + 4);
        if (va < VM_BASE || va + l > VM_END) { status = "overlay out of range"; return 0; }
        if (!memcmp(VMP(va), p + 8, l)) jp++; else if (!memcmp(VMP(va), p + 8 + l, l)) en++;
        p += 8 + 2 * l;
    }
    if (en == n) { status = "game files are already English"; orig_jp = 0; return 0; }
    if (jp != n) { status = "game version not recognised: left unchanged"; return 0; }
    orig_jp = 1; ovl_select(1);
    status = "English text applied to the Japanese files";
    return 1;
}

int ovl_can_japanese(void) { return orig_jp; }
int ovl_is_english(void) { return !orig_jp || selected_en; }
/* switch the text and pictures between the English overlay and the game's own Japanese (only for files that came in Japanese) */
void ovl_select(int english)
{
    if (!ovl || !orig_jp) return;
    const uint8_t *p = ovl + 8; uint32_t n = rd32(p); p += 4;
    for (uint32_t i = 0; i < n; i++) { uint32_t va = rd32(p), l = rd32(p + 4); memcpy(VMP(va), p + 8 + (english ? l : 0), l); p += 8 + 2 * l; }
    selected_en = english ? 1 : 0; active = selected_en;
    qda_reload();
}

const char *ovl_tk(int no, long *len)
{
    if (!active) return NULL;
    uint32_t n; const uint8_t *p = sec_tk(&n);
    for (uint32_t i = 0; i < n; i++) { uint32_t l = rd32(p + 4); if ((int)rd32(p) == no) { *len = l; return (const char *)p + 8; } p += 8 + l; }
    return NULL;
}

void ovl_fix_image(const char *name, Image *im)
{
    if (!active) return;
    uint32_t n; const uint8_t *p = sec_img(&n);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t crc = rd32(p + 32), w = rd32(p + 36), h = rd32(p + 40), nr = rd32(p + 44); const uint8_t *r = p + 48;
        if (!strcasecmp((const char *)p, name) && (int)w == im->w && (int)h == im->h && crc32_16(im->px, (size_t)w * h) == crc) {
            for (uint32_t k = 0; k < nr; k++) {
                uint32_t s = rd32(r), c = rd32(r + 4); r += 8;
                for (uint32_t j = 0; j < c && s + j < w * h; j++) im->px[s + j] = (uint16_t)(r[2 * j] | r[2 * j + 1] << 8);
                r += 2 * c;
            }
            return;
        }
        for (uint32_t k = 0; k < nr; k++) r += 8 + 2 * rd32(r + 4);
        p = r;
    }
}

const char *ovl_status(void) { return status; }

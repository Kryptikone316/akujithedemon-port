/* Akuji port: HUD (FUN_00461ba8) and bitmap font (FUN_004511ec) */
#include "game.h"

static void surf_blit(int s, int sx, int sy, int w, int h, int dx, int dy, int key)
{
    if (s < 0 || s >= 32 || !SURF[s]) return;
    gfx_blit(SURF[s], sx, sy, w, h, dx, dy, key);
}

/* font slot 0: font9x9-01.bmp, chars 0x20..0x7f, 32 per row, 9x9 cells, 8 px advance; style adds 2*style rows of cells.
 * That picture font has capitals only. Words with other letters (accents, Cyrillic, Chinese, ...) are drawn with the TTF font instead,
 * in the colours of the same style, with the same dark outline. */
#include "font.h"
#include "lang.h"
static uint16_t sty_fill[4], sty_out[4]; static int sty_ready;
static void sample_styles(void)
{
    sty_ready = 1;
    for (int st = 0; st < 4; st++) {
        sty_fill[st] = rgb565(255, 255, 255); sty_out[st] = rgb565(60, 30, 20);
        if (!SURF[0]) continue;
        uint16_t col[64]; int cnt[64]; int nc = 0; uint16_t dark = 0xffff; int dl = 9999;
        for (int y = 18 * st; y < 18 * st + 18 && y < SURF[0]->h; y++) for (int x = 0; x < 288 && x < SURF[0]->w; x++) {
            uint16_t p = SURF[0]->px[y * SURF[0]->w + x]; if (!p) continue;
            int lum = ((p >> 11) << 3) + ((p >> 5 & 63) << 2) + ((p & 31) << 3); if (lum < dl) { dl = lum; dark = p; }
            int k; for (k = 0; k < nc; k++) if (col[k] == p) { cnt[k]++; break; }
            if (k == nc && nc < 64) { col[nc] = p; cnt[nc++] = 1; }
        }
        int best = -1; for (int k = 0; k < nc; k++) if (col[k] != dark && (best < 0 || cnt[k] > cnt[best])) best = k;
        if (best >= 0) { sty_fill[st] = col[best]; sty_out[st] = dark; }
    }
}
static int ov_on; static uint16_t ov_fill, ov_out;   /* fixed colours for text drawn over the busy play field */
int hud_force_ttf;                                 /* draw the next text with the outline font (language names are mixed case) */
static int wants_ttf(const char *s)
{
    if (hud_force_ttf) return 1;
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c >= 0x80) return 1;
        if (lang_ttf_menus() && ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) return 1;
    }
    return 0;
}
extern int ttf_bold, ttf_small;
int font_text_width(const char *s) { if (!wants_ttf(s)) return (int)strlen(s) * 8; ttf_bold = ttf_small = 1; int w = ttf_width(s); ttf_bold = ttf_small = 0; return w; }
/* menu text is drawn bold; a word that is too wide for its place in bold is drawn plain before it is squeezed */
static int has_cjk(const char *s) { for (; *s; s++) if ((unsigned char)*s >= 0xe2) return 1; return 0; }      /* UTF-8 lead byte of anything from U+2000 up */
static int menu_bold_for(const char *s, int maxw)
{
    ttf_bold = ttf_small = 1; int wb = ttf_width(s); ttf_bold = 0; int wp = ttf_width(s); ttf_small = 0;
    return !(wb > maxw && wp <= maxw);
}
void font_text(int x, int y, int style, const char *s)
{
    if (wants_ttf(s)) {
        if (!sty_ready) sample_styles();
        if (style < 0 || style > 3) style = 0;
        int maxw = x == 0xee ? 62 : hud_force_ttf ? 50 : 318 - x;
        ttf_small = 1; ttf_bold = x == 0xee ? has_cjk(s) : menu_bold_for(s, maxw); ttf_small = 1;      /* the title menu words are all plain (the longest ones would not fit in bold) */
        ttf_text_fit(x, y - 5, s, ov_on ? ov_fill : sty_fill[style], ov_on ? ov_out : sty_out[style], maxw);    /* title menu: inside its frame */
        ttf_bold = ttf_small = 0;
        return;
    }
    for (int i = 0; s[i]; i++) {
        int c = (uint8_t)s[i]; if (c < 0x20 || c > 0x7f) continue;      /* original range is 0x20..0x5f + extra rows */
        int idx = c - 0x20;
        surf_blit(0, (idx % 32) * 9, (idx / 32) * 9 + 9 * style * 2, 9, 9, x + 8 * i, y, 1);
    }
}

static int heart_off, heart_idx, heart_cnt;
void hud_step(void)
{
    static const int hoff[] = {19, 38, 57, 38};
    if (++heart_cnt > 8) { heart_cnt = 0; heart_idx = (heart_idx + 1) & 3; heart_off = hoff[heart_idx]; }
}
void hud_draw(void)
{
    static const int goals[] = {20, 50, 70, 130, 160, 400, 999, 30, 90, 270, 999};
    char b[64];
    int mana = SV32(0x11c4), goal = goals[SV32(0x11dc) < 11 ? SV32(0x11dc) : 0];
    char t[32]; snprintf(t, sizeof t, "%3d/%-3d", mana, goal);
    char *tp = t; while (*tp == ' ') tp++;
    for (int e = (int)strlen(tp); e > 0 && tp[e - 1] == ' '; e--) tp[e - 1] = 0;
    snprintf(b, sizeof b, "@ %s", tp);
    font_text(8, 0x20, 0, b);
    { const char *tl = L("TIME"); int tw = font_text_width(tl), tx = 0xd0 + 32 - tw; ov_on = 1; ov_fill = rgb565(255, 196, 120); ov_out = rgb565(36, 14, 8); font_text(tx < 150 ? 150 : tx, 0xe0, 2, tl); ov_on = 0; }   /* ends where the original word ends, so it never runs into the clock */
    int sec = SV32(0x11bc);
    snprintf(b, sizeof b, "%.2d:%.2d:%.2d", sec / 0xe10, (sec / 0x3c) % 0x3c, sec % 0x3c);
    font_text(0xf8, 0xe0, 0, b);
    surf_blit(1, 0x60, 0, 0x74 - 0x60, 10, 7, 0x12, 1);
    int life = SV32(0x11b4), maxl = SV32(0x11b8);
    if (life < 0) life = SV32(0x11b4) = 0;
    if (maxl < life) life = SV32(0x11b4) = maxl;
    for (int i = 1; i <= life; i++) surf_blit(1, heart_off + 0x74, 0, 0x86 - 0x74, 0x14, i * 0x10 + 9, 8, 1);
    for (int i = life + 1; i <= maxl; i++) surf_blit(1, 0x74, 0, 0x86 - 0x74, 0x14, i * 0x10 + 9, 8, 1);
}

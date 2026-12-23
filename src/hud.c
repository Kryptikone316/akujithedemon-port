/* Akuji port: HUD (FUN_00461ba8) and bitmap font (FUN_004511ec) */
#include "game.h"

static void surf_blit(int s, int sx, int sy, int w, int h, int dx, int dy, int key)
{
    if (s < 0 || s >= 32 || !SURF[s]) return;
    gfx_blit(SURF[s], sx, sy, w, h, dx, dy, key);
}

/* font slot 0: font9x9-01.bmp, chars 0x20..0x7f, 32 per row, 9x9 cells, 8 px advance; style adds 2*style rows of cells */
void font_text(int x, int y, int style, const char *s)
{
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
    font_text(0xd0, 0xe0, 2, "TIME");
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

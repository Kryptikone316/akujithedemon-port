/* Akuji port: hidden debug menu (same rules as the other SF3500 ports): unlocked on the title menu with
 * Up Down Up Down Left Right Left Right L1 R1 (banner "DEBUG MENU UNLOCKED"), locked again at every launch, always compiled in, English only,
 * not mentioned in the README. While playing, SELECT (not with START held) opens it:
 *   INVULNERABLE, HEAL 1 HEART, FULL HEAL, FLY, STAGE (left/right, OK warps), FPS COUNTER, CPU USAGE, COORDINATES, CLOSE.
 * Invulnerable / fly reset when a game starts. The overlays (fps, cpu, coordinates) stay until switched off. */
#include <stdio.h>
#include "objs.h"
#include "platform.h"
#include "gfx.h"

int G_dbg_unlocked, G_dbg_invuln, G_dbg_fly, G_dbg_fps, G_dbg_cpu, G_dbg_coords;
long G_dbg_fps10; int G_dbg_cpu_pct, G_dbg_cpu_max;            /* measured by the main loop, once a second */
uint32_t dbg_keys, dbg_prev;                                      /* raw pad this frame / last frame */
int data_stage_entry(int stage, int out[4]);
int font_text_width(const char *s); int input_pressed_ok(void);

#define MODE_DBG 0x78
static int menu_ran, seq, hold_swallow, banner, dsel = 0, dstage = 1, rep;
static const uint32_t SEQ[10] = { PK_UP, PK_DOWN, PK_UP, PK_DOWN, PK_LEFT, PK_RIGHT, PK_LEFT, PK_RIGHT, PK_L1, PK_R1 };

void dbg_reset_game(void) { G_dbg_invuln = G_dbg_fly = 0; }       /* a new game / Continue starts clean */

void dbg_keys_frame(uint32_t keys) { dbg_prev = dbg_keys; dbg_keys = keys; }

/* title menu, main list: feed the unlock sequence; returns 1 when a confirm press this frame must be ignored (it is L1/R1 of the code) */
int dbg_title_step(void)
{
    uint32_t nw = dbg_keys & ~dbg_prev & (PK_UP | PK_DOWN | PK_LEFT | PK_RIGHT | PK_L1 | PK_R1);
    int swallow = 0;
    if (nw & (PK_L1 | PK_R1)) swallow = seq >= 8 || hold_swallow;
    if (nw) {
        if (nw == SEQ[seq]) seq++; else seq = nw == PK_UP ? 1 : 0;
        if (seq == 10) { seq = 0; G_dbg_unlocked = 1; banner = 150; hold_swallow = 1; swallow = 1; sound_play(1); }
    }
    if (!(dbg_keys & (PK_L1 | PK_R1))) hold_swallow = 0;
    if ((dbg_keys & (PK_L1 | PK_R1)) && hold_swallow) swallow = 1;
    if (banner > 0) { banner--; font_text((320 - font_text_width("DEBUG MENU UNLOCKED")) / 2, 6, 1, "DEBUG MENU UNLOCKED"); }
    return swallow;
}

int dbg_banner_on(void) { return banner > 0; }

/* play: SELECT opens the menu */
void dbg_play_step(void)
{
    if (menu_ran) { menu_ran = 0; return; }                       /* the frame the menu ran (and may have closed) never reopens it */
    if (!G_dbg_unlocked || G_mode != 0x3c) return;
    if ((dbg_keys & PK_TITLE) && !(dbg_prev & PK_TITLE) && !(dbg_keys & PK_PAUSE)) {
        G_mode = MODE_DBG; G_sel = 0; dsel = 0; sound_play(1);
        { int e[4]; if (dstage < 1 || dstage > 64) dstage = 1; (void)e; dstage = G_stage >= 1 && G_stage <= 64 ? G_stage : 1; }
    }
}

/* fly: replaces the player's own update (no gravity, no tile or object collision); the camera scrolls like the original's */
void dbg_fly_step(int32_t oa)
{
    int32_t *p = O[0];
    int sp = (INP[0x1c] || INP[0x1d]) ? 6 : 3;
    if (SV32(0x11b4) < 1) SV32(0x11b4) = 1;
    p[0x20] = IN32(0) * sp * 32; p[0x21] = IN32(4) * sp * 32;
    p[8] = 3; p[0x1c] = p[0x1d] = 0;
    FUN_00459d9c(oa, FUN_00459c1c(oa) & 0xff, 0);
    FUN_00459e08(oa, FUN_00459cd8(oa) & 0xff, 0);
    int lo = (8 + 0x800) * 32, hi = (312 + 0x800) * 32, ylo = (12 + 0x800) * 32, yhi = (228 + 0x800) * 32;
    if (p[0x1e] < lo) p[0x1e] = lo; if (p[0x1e] > hi) p[0x1e] = hi;
    if (p[0x1f] < ylo) p[0x1f] = ylo; if (p[0x1f] > yhi) p[0x1f] = yhi;
}
/* invulnerable: spikes and pits that kill outright (state 10) put the player back on the last firm ground instead */
static int sn_ok, sn_stage = -1; static int32_t sn_x, sn_y, sn_l[3][2];
void dbg_guard_pre(void)
{
    int32_t *p = O[0];
    if (!G_dbg_invuln || G_mode != 0x3c) { sn_ok = 0; return; }
    if (p[8] == 3 || !sn_ok || sn_stage != G_stage) {
        if (p[8] == 10 || p[8] == 9) return;
        sn_ok = 1; sn_stage = G_stage; sn_x = p[0x1e]; sn_y = p[0x1f];
        for (int l = 0; l < 3; l++) { sn_l[l][0] = LI[l][0]; sn_l[l][1] = LI[l][1]; }
    }
}
void dbg_guard_post(void)
{
    int32_t *p = O[0];
    if (!G_dbg_invuln || !sn_ok || G_mode != 0x3c || p[8] != 10) return;
    p[0x1e] = sn_x; p[0x1f] = sn_y; p[0x20] = p[0x21] = 0; p[8] = 2; p[0x12] = 0;
    for (int l = 0; l < 3; l++) { LI[l][0] = sn_l[l][0]; LI[l][1] = sn_l[l][1]; }
}
static void fly_off(void) { int32_t *p = O[0]; p[0x20] = p[0x21] = 0; p[8] = 2; }

/* overlays: fps / cpu top right, tags top middle, coordinates bottom left */
void dbg_overlay(void)
{
    if (!G_dbg_unlocked || (G_mode != 0x3c && G_mode != MODE_DBG)) return;
    char b[64];
    if (G_dbg_fps) { snprintf(b, sizeof b, "FPS %ld.%ld", G_dbg_fps10 / 10, G_dbg_fps10 % 10); font_text(318 - font_text_width(b), 2, 0, b); }
    if (G_dbg_cpu) { snprintf(b, sizeof b, "CPU %d%% MAX %d%%", G_dbg_cpu_pct, G_dbg_cpu_max); font_text(318 - font_text_width(b), G_dbg_fps ? 13 : 2, 0, b); }
    if (G_dbg_invuln || G_dbg_fly) { snprintf(b, sizeof b, "%s%s%s", G_dbg_invuln ? "INV" : "", G_dbg_invuln && G_dbg_fly ? " " : "", G_dbg_fly ? "FLY" : ""); font_text(110, 2, 1, b); }
    if (G_dbg_coords) {
        long wx = (LI[0][0] - 0x10000) + (O[0][0x1e] - 0x10000), wy = (LI[0][1] - 0x10000) + (O[0][0x1f] - 0x10000);
        int tw = LI[0][4] ? LI[0][4] : 32, th = LI[0][5] ? LI[0][5] : 32;
        snprintf(b, sizeof b, "ST %d  X %ld Y %ld  T %ld,%ld", G_stage, wx / 32, wy / 32, wx / 32 / tw, wy / 32 / th);
        font_text(3, 228, 0, b);
    }
}

static const char *ROW[9] = { "INVULNERABLE", "HEAL 1 HEART", "FULL HEAL", "FLY", "STAGE", "FPS COUNTER", "CPU USAGE", "COORDINATES", "CLOSE" };
void dbg_menu(void)
{
    uint32_t nw = dbg_keys & ~dbg_prev; menu_ran = 1;
    int dy = ((nw & PK_DOWN) ? 1 : 0) - ((nw & PK_UP) ? 1 : 0), dx = ((nw & PK_RIGHT) ? 1 : 0) - ((nw & PK_LEFT) ? 1 : 0);
    if (dsel == 4) {                                              /* the stage number repeats while left/right stay down */
        uint32_t h = dbg_keys & (PK_LEFT | PK_RIGHT);
        if (h && h == (dbg_prev & (PK_LEFT | PK_RIGHT))) { if (++rep > 20 && rep % 4 == 0) dx = h == PK_RIGHT ? 1 : -1; } else rep = 0;
    } else rep = 0;
    int ok = input_pressed_ok(), close = (nw & (PK_TITLE | PK_PAUSE)) != 0;
    if (dy) { dsel = (dsel + dy + 9) % 9; sound_play(0); }
    int act = ok || dx;
    {   uint32_t *w = (uint32_t *)gfx_fb;                         /* half brightness, two pixels per step (the general dim was ~7 ms a frame on the device) */
        for (int i = 0; i < 320 * 240 / 2; i++) w[i] = (w[i] >> 1) & 0x7bef7bef; }
    switch (dsel) {
    case 0: if (act) { G_dbg_invuln ^= 1; sound_play(1); } break;
    case 1: if (ok) { if (SV32(0x11b4) < SV32(0x11b8)) SV32(0x11b4)++; FUN_00450fd8(Vi(Vi(SL(0x46ce38)) + 0x2dc), 0x10, 1); } break;
    case 2: if (ok) { SV32(0x11b4) = SV32(0x11b8); FUN_00450fd8(Vi(Vi(SL(0x46ce38)) + 0x2dc), 0x10, 1); } break;
    case 3: if (act) { G_dbg_fly ^= 1; if (!G_dbg_fly) fly_off(); sound_play(1); } break;
    case 4:
        if (dx) { dstage = (dstage - 1 + dx + 64) % 64 + 1; sound_play(0); }
        if (ok) {
            int e[4];
            if (data_stage_entry(dstage, e)) { sound_play(2); break; }
            G_stage = dstage; SV32(0x11a4) = e[0]; SV32(0x11a8) = e[1]; SV32(0x11ac) = e[2]; SV32(0x11b0) = e[3];
            G_dbg_fly = 0; G_mode = 0x1e; G_phase = 0; sound_play(1); return;
        }
        break;
    case 5: if (act) { G_dbg_fps ^= 1; sound_play(1); } break;
    case 6: if (act) { G_dbg_cpu ^= 1; sound_play(1); } break;
    case 7: if (act) { G_dbg_coords ^= 1; sound_play(1); } break;
    case 8: if (ok) close = 1; break;
    }
    font_text(70, 0x14, 1, "- DEBUG -");
    for (int i = 0; i < 9; i++) {
        char v[32] = "";
        if (i == 0) snprintf(v, sizeof v, "%s", G_dbg_invuln ? "ON" : "OFF");
        if (i == 3) snprintf(v, sizeof v, "%s", G_dbg_fly ? "ON" : "OFF");
        if (i == 4) snprintf(v, sizeof v, "< %d >", dstage);
        if (i == 5) snprintf(v, sizeof v, "%s", G_dbg_fps ? "ON" : "OFF");
        if (i == 6) snprintf(v, sizeof v, "%s", G_dbg_cpu ? "ON" : "OFF");
        if (i == 7) snprintf(v, sizeof v, "%s", G_dbg_coords ? "ON" : "OFF");
        font_text(50, 0x2a + i * 0x12, i == dsel ? 1 : 2, ROW[i]);
        if (v[0]) font_text(190, 0x2a + i * 0x12, 0, v);
    }
    font_text(36, 0x2a + dsel * 0x12, 1, ">");
    if (close) { G_mode = 0x3c; sound_play(1); }
}

int32_t FUN_00458138(int32_t param_1)                /* the player is hurt (contact damage); translated, with the debug menu's invulnerability in front */
{
  if (G_dbg_invuln || G_dbg_fly) return 0;
  uint32_t puVar1;
  int32_t iVar2;
  int32_t iVar3;
  uint32_t uVar4;
  int32_t iVar5;
  int32_t local_14;
  
  puVar1 = SL(0x046cb68);
  if (Vi(SL(0x046cb68) + 0x20) - 6U < 2) {
    FUN_004610c4(0x02,8,Vi(SL(0x046cb68) + 0x78) + -0x10000,
                 Vi(SL(0x046cb68) + 0x7c) + -0x10000);
  }
  FUN_00450fd8(Vi(Vi(SL(0x046ce38)) + 0x2dc),0xb,0x01);
  Vu(puVar1 + 0x70) = 0x5a;
  Vu(puVar1 + 0x74) = 0x5a;
  Vu(puVar1 + 0x20) = 8;
  Vu(puVar1 + 0x84) = 0xffffffc0;
  if (Vi(puVar1 + 0x88) == 0) {
    Vu(puVar1 + 0x80) = 0xffffffc0;
  }
  else {
    Vu(puVar1 + 0x80) = 0x40;
  }
  if (0 < param_1) {
    local_14 = param_1;
    do {
      iVar5 = 0;
      do {
        iVar2 = FUN_004610c4(0x02,0xd,(Vi(SL(0x046cff0) + 0x11b4) * 0x10 + 0x14) * 0x20,
                             0x200);
        iVar3 = FUN_00402ac4(4);
        Vi(puVar1 + iVar2 * 0x104 + 0x88) = iVar3 + iVar5 * 8 + 8;
        iVar3 = FUN_00402ac4(0x10);
        uVar4 = (int)(1U - iVar5) >> 0x1f;
        Vu(puVar1 + iVar2 * 0x104 + 0x84) =
             iVar3 + ((1U - iVar5 ^ uVar4) - uVar4) * 0x10 + -0x20;
        iVar5 = iVar5 + 1;
      } while (iVar5 != 3);
      Vi(SL(0x046cff0) + 0x11b4) = Vi(SL(0x046cff0) + 0x11b4) + -1;
    } while ((Vi(SL(0x046cff0) + 0x11b4) != 0) && (local_14 = local_14 + -1, local_14 != 0)
            );
  }
  return 0;
  return 0;
}

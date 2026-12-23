/* Akuji port: game flow (the original's timer callback FUN_00464d2c) */
#include "vmcode.h"
#include "objs.h"
#include "platform.h"

void anim_setup(int group);

/* FUN_004653c8: clear the per-stage state; keep != 0 leaves the stage number (and for 2 also the layer positions) alone */
void reset_world(int keep)
{
    if (keep == 0) G_stage = 0;
    G_phase = 0; G_sub = 0; Vi(SL(0x46d29c)) = 0; G_sel = 0;
    for (int i = 0; i < 256; i++) { int32_t s = SPRP(i); Vb(s + 0x3d) = 0; Vi(s + 0x34) = 0; }
    Vb(SL(0x46d314)) = 0; Vi(SL(0x46ced0)) = 0;
    if (keep != 2) for (int l = 0; l < 3; l++) { LI[l][0] = LI[l][1] = LI[l][2] = LI[l][3] = 0; }
    for (int i = 0; i < 256; i++) { int32_t *o = O[i]; o[2] = 0; o[0x2e] = -1; o[4] = -1; }
    memset(SAVE + 0xfaa, 0, 0x1f5);                       /* flags 4000+ are per stage */
    for (int i = 0; i < nev; i++) { EVARR(i)->spawned = 0; EVARR(i)->live = 0; }
    Vi(SL(0x46ce7c)) = 0; Vi(SL(0x46d334)) = 0; Vi(SL(0x46d028)) = 0; Vi(SL(0x46d218)) = 0; Vi(SL(0x46cc98)) = 0;
    Vi(SL(0x46cf24)) = 0; Vi(SL(0x46cf28)) = 0; Vi(SL(0x46cd00)) = 0; Vi(SL(0x46cda0)) = 0;
}

void new_game(void)
{
    uint8_t *v = SAVE;
    G_phase = 0; G_mode = 0x1e;
    SV32(0x11b8) = 3; SV32(0x11b4) = 3; SV32(0x11bc) = 0; SV32(0x11c0) = 0; SV32(0x11d8) = 0; SV32(0x11dc) = 0;
    SV32(0x11cc) = 0; SV32(0x11d0) = 0x68; v[4] = v[5] = v[6] = v[7] = 0; SV32(0x11c4) = 0; SV32(0x11c8) = 300;
    SV32(0x11e0) = Vi(SL(0x46d0e8) + 4);
    memset(v + 10, 0, 0x1195);
    if (VMP(SL(0x46d0e8))[0x1c] == 1) v[0x4ab] = 1;
    if (VMP(SL(0x46d0e8))[0x1d] == 1) v[0x4b4] = 1;
    v[0x11] = v[0x12] = v[0x13] = 0;
    G_stage = 1;
    SV32(0x11a4) = 0x60; SV32(0x11a8) = 0x73; SV32(0x11ac) = 0; SV32(0x11b0) = 0x1c0;
    SV32(0x11d4) = 1;
    v[10] = 1; v[0x14] = 0; v[0xf] = 0; v[0x10] = 0;
    if (SV32(0x11e0) == 0) v[0x14] = 1;
    if (SV32(0x11e0) == 1) v[0xf] = 1;
    if (SV32(0x11e0) == 2) v[0x10] = 1;
}

/* FUN_00465a1c + FUN_00462210: enter stage G_stage and start playing */
void enter_stage(void)
{
    reset_world(1);
    stage_enter(G_stage);
    anim_setup(STG[G_stage][0x12]);
    G_solid = 0x32; G_deadtile = 0x1d;
    switch (STG[G_stage][0x12]) { case 3: case 6: case 7: case 8: G_solid = 0x3c; break; case 5: G_solid = 0x46; break;
                                  case 9: G_solid = 0x50; G_deadtile = 1000; break; default: break; }
    G_phase = 0; G_mode = 0x3c; G_sub = 0;
    LI[0][0] = SV32(0x11ac) * 0x20 + 0x10000; LI[0][1] = SV32(0x11b0) * 0x20 + 0x10000;
    for (int l = 1; l < 3; l++) { LI[l][0] = LI[l][1] = 0x10000; }
    int s = FUN_004610c4(0, 1, SV32(0x11a4) << 5, SV32(0x11a8) << 5);
    O[s][0x88 / 4] = SV32(0x11d8);
}

void game_init(const char *dir)
{
    plat_init();
    audio_init(dir);
}

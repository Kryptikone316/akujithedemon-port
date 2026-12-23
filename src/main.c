/* Akuji port: headless harness: akuji_test <gamedir> <frames> <out.ppm> */
#include "game.h"
#include "platform.h"
void input_begin(uint32_t); void input_end(void);

void world_init(void);

void new_game(void)
{
    memset(SAVE, 0, sizeof SAVE);
    SV32(0x11b8) = 3; SV32(0x11b4) = 3; SV32(0x11d0) = 0x68; SV32(0x11c8) = 300;
    FLAG(0) = 1;
    SV32(0x11a4) = 0x60; SV32(0x11a8) = 0x73; SV32(0x11ac) = 0; SV32(0x11b0) = 0x1c0; SV32(0x11d4) = 1;
    SV32(0x11a0) = 1;
}

extern void anim_setup(int group);
void enter_stage(int n)
{
    memset(O, 0, sizeof O); memset(SPR, 0, sizeof SPR);
    stage_enter(n);
    anim_setup(G_group);
    G_mode = 0x3c;
    LI[0][0] = SV32(0x11ac) * 0x20 + 0x10000; LI[0][1] = SV32(0x11b0) * 0x20 + 0x10000;
    for (int l = 1; l < 3; l++) { LI[l][0] = LI[l][1] = 0x10000; }
    int s = spawn(0, 1, SV32(0x11a4) << 5, SV32(0x11a8) << 5);
    O[s][0x88 / 4] = SV32(0x11d8);
}

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: akuji_test <gamedir> <frames> <out.ppm>\n"); return 2; }
    if (data_init(argv[1])) return 1;
    world_init();
    new_game();
    if (getenv("AKUJI_CAMY")) SV32(0x11b0) = atoi(getenv("AKUJI_CAMY"));
    if (getenv("AKUJI_PY")) SV32(0x11a8) = atoi(getenv("AKUJI_PY"));
    enter_stage(1);
    int n = atoi(argv[2]);
    plat_init();
    for (int i = 0; i < n; i++) {
        LI[0][2] = LI[0][3] = 0;
        input_begin(plat_keys());
        ev_spawn(); frame_update();
        input_end();
    }
    if (getenv("AKUJI_DEBUG")) fprintf(stderr, "cam=(%d,%d) player x=%d y=%d state=%d dx=%d dy=%d\n", (LI[0][0]>>5)-0x800, (LI[0][1]>>5)-0x800, O[0][0x1e]/32-0x800, O[0][0x1f]/32-0x800, O[0][8], O[0][0x20], O[0][0x21]);
    frame_draw();
    return gfx_save_ppm(argv[3]) ? 1 : 0;
}

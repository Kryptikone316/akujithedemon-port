/* Akuji port: headless harness: akuji_test <gamedir> <frames> <out.ppm> */
#include "game.h"
#include "platform.h"
void input_begin(uint32_t); void input_end(void);

void world_init(void);

void new_game(void); void enter_stage(void); void game_init(const char *);

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: akuji_test <gamedir> <frames> <out.ppm>\n"); return 2; }
    if (data_init(argv[1])) return 1;
    game_init(argv[1]);
    new_game();
    if (getenv("AKUJI_CAMY")) SV32(0x11b0) = atoi(getenv("AKUJI_CAMY"));
    if (getenv("AKUJI_PY")) SV32(0x11a8) = atoi(getenv("AKUJI_PY"));
    enter_stage();
    int n = atoi(argv[2]);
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

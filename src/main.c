/* Akuji port: headless harness: akuji_test <gamedir> <frames> <out.ppm> */
#include "game.h"
#include "platform.h"
#include "font.h"
void input_begin(uint32_t); void input_end(void);

void world_init(void);

void new_game(void); void enter_stage(void); void game_init(const char *);

void game_frame(uint32_t keys);
int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: akuji_test <gamedir> <frames> <out.ppm>\n"); return 2; }
    if (data_init(argv[1])) return 1;
    game_init(argv[1]);
    font_init(getenv("AKUJI_FONT") ? getenv("AKUJI_FONT") : "/usr/share/fonts/liberation-fonts/LiberationSans-Regular.ttf");
    if (getenv("AKUJI_GAME")) {                      /* skip the title: straight into a new game */
        new_game();
        if (getenv("AKUJI_CAMY")) SV32(0x11b0) = atoi(getenv("AKUJI_CAMY"));
        if (getenv("AKUJI_PY")) SV32(0x11a8) = atoi(getenv("AKUJI_PY"));
        if (getenv("AKUJI_STAGE")) G_stage = atoi(getenv("AKUJI_STAGE"));
        enter_stage();
    } else G_mode = 10;
    int n = atoi(argv[2]);
    for (int i = 0; i < n && G_mode != 999; i++) {
        game_frame(plat_keys());
        if (getenv("AKUJI_SHOT") && i == atoi(getenv("AKUJI_SHOT"))) gfx_save_ppm(getenv("AKUJI_SHOTFILE") ? getenv("AKUJI_SHOTFILE") : "/tmp/shot.ppm");
    }
    if (getenv("AKUJI_DEBUG")) fprintf(stderr, "mode=%x cam=(%d,%d) player x=%d y=%d state=%d dx=%d dy=%d\n", G_mode, (LI[0][0]>>5)-0x800, (LI[0][1]>>5)-0x800, O[0][0x1e]/32-0x800, O[0][0x1f]/32-0x800, O[0][8], O[0][0x20], O[0][0x21]);
    return gfx_save_ppm(argv[3]) ? 1 : 0;
}

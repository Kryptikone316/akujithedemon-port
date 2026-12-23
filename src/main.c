/* Akuji port: headless harness: akuji_test <gamedir> <frames> <out.ppm> */
#include "game.h"
#include "platform.h"
#include "font.h"
#include "overlay.h"
void input_begin(uint32_t); void input_end(void);

void world_init(void);

void settings_load(void); void new_game(void); void enter_stage(void); void game_init(const char *);

void game_frame(uint32_t keys); void reset_world(int); void ending_begin(void); void music_frame(void);
int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: akuji_test <gamedir> <frames> <out.ppm>\n"); return 2; }
    G_ovl_path = getenv("AKUJI_OVL");
    char root[640]; if (fs_open_game(argv[1], root, sizeof root)) { fprintf(stderr, "no game in %s\n", argv[1]); return 1; }
    if (data_init(root)) return 1;
    game_init(root); settings_load();
    font_init(getenv("AKUJI_FONT") ? getenv("AKUJI_FONT") : "/usr/share/fonts/liberation-fonts/LiberationSans-Regular.ttf");
    if (getenv("AKUJI_GAME")) {                      /* skip the title: straight into a new game */
        new_game();
        if (getenv("AKUJI_CAMY")) SV32(0x11b0) = atoi(getenv("AKUJI_CAMY"));
        if (getenv("AKUJI_PY")) SV32(0x11a8) = atoi(getenv("AKUJI_PY"));
        if (getenv("AKUJI_STAGE")) G_stage = atoi(getenv("AKUJI_STAGE"));
        enter_stage();
    } else G_mode = 10;
    if (getenv("AKUJI_END")) { if (!getenv("AKUJI_GAME")) { new_game(); enter_stage(); } reset_world(0); ending_begin(); }
    int n = atoi(argv[2]);
    for (int i = 0; i < n && G_mode != 999; i++) {
        if (getenv("AKUJI_KILL") && i == atoi(getenv("AKUJI_KILL"))) { O[0][8] = 10; O[0][0x12] = 0; }
        game_frame(plat_keys()); music_frame();
        if (getenv("AKUJI_SHOTLIST")) {      /* AKUJI_SHOTLIST=100,2000 AKUJI_SHOTDIR=dir */
            for (const char *l = getenv("AKUJI_SHOTLIST"); l && *l; ) {
                char *e; long f = strtol(l, &e, 10);
                if (f == i) { char nm[600]; snprintf(nm, sizeof nm, "%s/f%05ld.ppm", getenv("AKUJI_SHOTDIR") ? getenv("AKUJI_SHOTDIR") : "/tmp", f); gfx_save_ppm(nm); }
                l = *e == ',' ? e + 1 : e;
                if (e == l && *l) break;
            }
        }
        if (getenv("AKUJI_SHOT") && i == atoi(getenv("AKUJI_SHOT"))) gfx_save_ppm(getenv("AKUJI_SHOTFILE") ? getenv("AKUJI_SHOTFILE") : "/tmp/shot.ppm");
    }
    if (getenv("AKUJI_DEBUG")) fprintf(stderr, "mode=%x cam=(%d,%d) player x=%d y=%d state=%d dx=%d dy=%d\n", G_mode, (LI[0][0]>>5)-0x800, (LI[0][1]>>5)-0x800, O[0][0x1e]/32-0x800, O[0][0x1f]/32-0x800, O[0][8], O[0][0x20], O[0][0x21]);
    return gfx_save_ppm(argv[3]) ? 1 : 0;
}

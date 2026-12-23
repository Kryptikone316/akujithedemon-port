/* Akuji port: game executable (device and desktop): akuji <gamedir> [font.ttf] */
#include "game.h"
#include "platform.h"
#include "font.h"
#include <unistd.h>
void game_frame(uint32_t keys); void game_init(const char *dir); void music_frame(void); int music_init(const char *sf2);

int main(int argc, char **argv)
{
    char exedir[512] = ".";
    ssize_t n = readlink("/proc/self/exe", exedir, sizeof exedir - 1);
    if (n > 0) { exedir[n] = 0; char *s = strrchr(exedir, '/'); if (s) *s = 0; }
    const char *dir = argc > 1 ? argv[1] : "gamedata";
    char fontp[640]; snprintf(fontp, sizeof fontp, "%s", argc > 2 ? argv[2] : "");
    if (!fontp[0]) snprintf(fontp, sizeof fontp, "%s/font.ttf", exedir);
    if (data_init(dir)) { fprintf(stderr, "akuji: cannot load the game files from %s\n", dir); return 1; }
    game_init(dir);
    if (font_init(fontp)) fprintf(stderr, "akuji: no font at %s (text will not show)\n", fontp);
    { char sf[640]; snprintf(sf, sizeof sf, "%s/soundfont.sf2", exedir); if (music_init(sf)) fprintf(stderr, "akuji: no soundfont at %s (no music)\n", sf); }
    G_mode = 10;
    while (G_mode != 999 && !plat_quit_requested()) {
        game_frame(plat_keys());
        plat_present(gfx_fb);
        music_frame();
        plat_wait_frame();
    }
    audio_shutdown();
    plat_shutdown();
    return 0;
}

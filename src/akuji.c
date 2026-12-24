/* Akuji port: game executable (device and desktop): akuji <gamedir> [font.ttf] */
#include "game.h"
#include "platform.h"
#include "font.h"
#include "overlay.h"
#include "lang.h"
#include <unistd.h>
#include <time.h>
void settings_load(void); void game_frame(uint32_t keys); void game_init(const char *dir); void music_frame(void); int music_init(const char *sf2);

static void show_error(const char *fontp, const char *dir, const char *miss)
{
    plat_init(); font_init(fontp);
    char l1[200], l2[200]; snprintf(l1, sizeof l1, "Can't find %s", miss); snprintf(l2, sizeof l2, "in %s", dir);
    const char *lines[] = { "AKUJI THE DEMON", "", l1, l2, "", "Copy the game's own files (akuji.exe,", "bmp.qda and the data, map, midi and wav", "folders) into that folder.", "See the port's README.", NULL };
    for (int fr = 0; fr < 600; fr++) {
        gfx_clear(0);
        for (int i = 0; lines[i]; i++) { int w = ttf_width(lines[i]); ttf_text((320 - w) / 2, 40 + i * 18, lines[i], 0xffff, 0); }
        plat_present(gfx_fb); if (plat_keys() & (PK_JUMP | PK_FIRE | PK_PAUSE)) break; plat_wait_frame();
    }
    plat_shutdown();
}

int main(int argc, char **argv)
{
    char exedir[512] = ".";
    ssize_t n = readlink("/proc/self/exe", exedir, sizeof exedir - 1);
    if (n > 0) { exedir[n] = 0; char *s = strrchr(exedir, '/'); if (s) *s = 0; }
    const char *dir = argc > 1 ? argv[1] : "gamedata";
    char fontp[640]; snprintf(fontp, sizeof fontp, "%s", argc > 2 ? argv[2] : "");
    if (!fontp[0]) snprintf(fontp, sizeof fontp, "%s/font.ttf", exedir);
    /* bring-your-own files: find them (a folder or the download zip) and say what is missing on screen instead of just quitting */
    char root[640];
    if (fs_open_game(dir, root, sizeof root)) { fprintf(stderr, "akuji: no game found in %s\n", dir); show_error(fontp, dir, "akuji.exe"); return 1; }
    dir = root;
    {   static const char *need[] = { "bmp.qda", "data/stage.dat", "map/001.map", NULL };
        const char *miss = NULL;
        for (int i = 0; need[i] && !miss; i++) { char p[1300]; snprintf(p, sizeof p, "%s/%s", dir, need[i]); FILE *f = ci_fopen(p, "rb"); if (f) fclose(f); else miss = need[i]; }
        if (miss) { fprintf(stderr, "akuji: %s not found in %s\n", miss, dir); show_error(fontp, dir, miss); return 1; }
    }
    { char sd[640]; snprintf(sd, sizeof sd, "%s/save", exedir); fs_set_save_dir(sd); }
    char ovp[640]; snprintf(ovp, sizeof ovp, "%s/english.ovl", exedir); G_ovl_path = ovp;
    if (data_init(dir)) { fprintf(stderr, "akuji: cannot load the game files from %s\n", dir); show_error(fontp, dir, "a usable akuji.exe (v1.01)"); return 1; }
    game_init(dir);
    if (font_init(fontp)) fprintf(stderr, "akuji: no font at %s (text will not show)\n", fontp);
    { char sf[640]; snprintf(sf, sizeof sf, "%s/soundfont.sf2", exedir); if (music_init(sf)) fprintf(stderr, "akuji: no soundfont at %s (no music)\n", sf); }
    lang_init(exedir); settings_load();                               /* language, volumes, unlocks */
    G_mode = 10;
    /* timing log, one line per 10 s: how long the game + drawing take per frame, and how often a frame ran over 16.7 / 25 ms */
    struct timespec ta, tb, t0; clock_gettime(CLOCK_MONOTONIC, &t0);
    int nf = 0, late = 0, vlate = 0; double sum = 0, mx = 0; uint32_t last_keys = 0; int ntrace = 0, frameno = 0; struct timespec t0_all = t0;
    while (G_mode != 999 && !plat_quit_requested()) {
        clock_gettime(CLOCK_MONOTONIC, &ta);
        uint32_t keys = plat_keys();
        if (G_mode == 0x3c && keys != last_keys && ntrace < 1500) {      /* what the pad delivered and what the player was doing (for tracking down input complaints) */
            ntrace++; fprintf(stderr, "in: f=%d t=%.3f keys=%s%s%s%s%s%s%s st=%d vx=%d vy=%d stage=%d pos=(%ld,%ld)\n", frameno,
                (ta.tv_sec - t0_all.tv_sec) + (ta.tv_nsec - t0_all.tv_nsec) / 1e9,
                keys & PK_LEFT ? "L" : "-", keys & PK_RIGHT ? "R" : "-", keys & PK_UP ? "U" : "-", keys & PK_DOWN ? "D" : "-",
                keys & PK_JUMP ? "A" : "-", keys & PK_FIRE ? "B" : "-", keys & PK_PAUSE ? "S" : "-", O[0][8], O[0][0x20], O[0][0x21], G_stage, diag_wx() / 32, diag_wy() / 32);
        }
        last_keys = keys; frameno++;
        game_frame(keys);
        diag_frame(keys, frameno);
        plat_present(gfx_fb);
        music_frame();
        clock_gettime(CLOCK_MONOTONIC, &tb);
        double ms = (tb.tv_sec - ta.tv_sec) * 1000.0 + (tb.tv_nsec - ta.tv_nsec) / 1e6;
        sum += ms; if (ms > mx) mx = ms; if (ms > 16.7) late++; if (ms > 25) vlate++; nf++;
        double el = (tb.tv_sec - t0.tv_sec) + (tb.tv_nsec - t0.tv_nsec) / 1e9;
        if (el >= 10.0) {
            fprintf(stderr, "perf: %.1f frames/s, work avg %.1f max %.1f ms, over 16.7 ms: %d, over 25 ms: %d (mode %x)\n", nf / el, sum / nf, mx, late, vlate, G_mode);
            nf = late = vlate = 0; sum = mx = 0; t0 = tb;
        }
        plat_wait_frame();
    }
    audio_shutdown();
    plat_shutdown();
    return 0;
}

/* Akuji port: headless harness: akuji_test <gamedir> <frames> <out.ppm> */
#include "game.h"
#include "platform.h"
#include "font.h"
#include "overlay.h"
#include "lang.h"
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
    game_init(root); { const char *ld = getenv("AKUJI_LANGDIR"); lang_init(ld ? ld : "."); } settings_load(); if (getenv("AKUJI_LANG")) lang_set_code(getenv("AKUJI_LANG"));
    font_init(getenv("AKUJI_FONT") ? getenv("AKUJI_FONT") : "/usr/share/fonts/liberation-fonts/LiberationSans-Regular.ttf");
    if (getenv("AKUJI_TABLES")) {
        uint32_t t[][2] = {{0x46d1ec, 12}, {0x46d010, 8}, {0x46d2f0, 6}, {0x46d1a0, 4}, {0x46cedc, 24}};
        for (int k = 0; k < 5; k++) { printf("table %x\n", t[k][0]); for (uint32_t i = 0; i < t[k][1]; i++) { uint32_t a = Vu(SL(t[k][0]) + i * 4); printf("  %u %06x %s\n", i, a, a >= 0x451000 && a < 0x468000 ? (const char *)VMP(a) : "-"); } }
        return 0;
    }
    if (getenv("AKUJI_STRDUMP")) {                       /* every Delphi string constant of the program: address, text */
        for (uint32_t a = 0x451000; a < 0x470000; a += 4) {
            if (Vu(a) != 0xffffffffu) continue;
            uint32_t n = Vu(a + 4); if (n == 0 || n > 120 || Vb(a + 8 + n) != 0) continue;
            int ok = 1; for (uint32_t i = 0; i < n; i++) { uint8_t c = Vb(a + 8 + i); if (c < 32 || c > 126) ok = 0; }
            if (ok) printf("%06x %.*s\n", a + 8, (int)n, VMP(a + 8));
        }
        return 0;
    }
    if (getenv("AKUJI_FITREPORT")) { extern void lang_fit_report(void); lang_fit_report(); return 0; }
    if (getenv("AKUJI_MSGDUMP")) {
        extern void msg_dump(const char *raw);
        for (int no = 0; no < 100; no++) {
            char p[600], rel[64]; long n = 0; snprintf(rel, sizeof rel, "data/tk%03d.dat", no);
            char *buf = NULL; const char *o = ovl_tk(no, &n);
            if (o) { buf = malloc(n + 1); memcpy(buf, o, n); buf[n] = 0; }
            else { snprintf(p, sizeof p, "%s/%s", root, rel); FILE *f = ci_fopen(p, "rb"); if (!f) continue;
                fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET); buf = malloc(n + 1); n = fread(buf, 1, n, f); buf[n] = 0; fclose(f); }
            printf("tk%03d\n", no);
            int li = 0; for (char *ln = strtok(buf, "\n"); ln; ln = strtok(NULL, "\n"), li++) {
                const char *tr = lang_tk(no, li); char u[4096];
                if (!tr) { sjis_to_utf8(ln, u, sizeof u); tr = u; }
                printf(" line %d:\n", li); msg_dump(tr); }
            free(buf);
        }
        return 0;
    }
    if (getenv("AKUJI_GAME")) {                      /* skip the title: straight into a new game */
        new_game();
        if (getenv("AKUJI_CAMY")) SV32(0x11b0) = atoi(getenv("AKUJI_CAMY"));
        if (getenv("AKUJI_PY")) SV32(0x11a8) = atoi(getenv("AKUJI_PY"));
        if (getenv("AKUJI_STAGE")) G_stage = atoi(getenv("AKUJI_STAGE"));
        enter_stage();
    } else G_mode = 10;
    if (getenv("AKUJI_END")) { if (!getenv("AKUJI_GAME")) { new_game(); enter_stage(); } reset_world(0); ending_begin(); }
    if (getenv("AKUJI_MSG")) { extern void msg_test_start(const char *); msg_test_start(getenv("AKUJI_MSG")); }
    int n = atoi(argv[2]);
    for (int i = 0; i < n && G_mode != 999; i++) {
        if (getenv("AKUJI_KILL") && i == atoi(getenv("AKUJI_KILL"))) { O[0][8] = 10; O[0][0x12] = 0; }
        game_frame(plat_keys()); music_frame();
        if (getenv("AKUJI_TRACE")) fprintf(stderr, "t %d x=%d y=%d vx=%d vy=%d st=%d\n", i, O[0][0x1e], O[0][0x1f], O[0][0x20], O[0][0x21], O[0][8]);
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

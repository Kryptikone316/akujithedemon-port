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
    if (getenv("AKUJI_MKSAVE")) {                    /* AKUJI_MKSAVE=file AKUJI_STAGE/PX/PY/CAMX/CAMY: write a save.dat of a new game placed there (Wine reference runs) */
        new_game();
        if (getenv("AKUJI_CAMY")) SV32(0x11b0) = atoi(getenv("AKUJI_CAMY"));
        if (getenv("AKUJI_CAMX")) SV32(0x11ac) = atoi(getenv("AKUJI_CAMX"));
        if (getenv("AKUJI_PX")) SV32(0x11a4) = atoi(getenv("AKUJI_PX"));
        if (getenv("AKUJI_PY")) SV32(0x11a8) = atoi(getenv("AKUJI_PY"));
        if (getenv("AKUJI_STAGE")) G_stage = atoi(getenv("AKUJI_STAGE"));
        SV32(0x11a0) = G_stage;
        FILE *sf = fopen(getenv("AKUJI_MKSAVE"), "wb"); fwrite(SAVE, 1, 0x11e4, sf); fclose(sf);
        return 0;
    }
    if (getenv("AKUJI_GAME")) {                      /* skip the title: straight into a new game */
        new_game();
        if (getenv("AKUJI_CAMY")) SV32(0x11b0) = atoi(getenv("AKUJI_CAMY"));
        if (getenv("AKUJI_CAMX")) SV32(0x11ac) = atoi(getenv("AKUJI_CAMX"));
        if (getenv("AKUJI_PX")) SV32(0x11a4) = atoi(getenv("AKUJI_PX"));
        if (getenv("AKUJI_PY")) SV32(0x11a8) = atoi(getenv("AKUJI_PY"));
        if (getenv("AKUJI_STAGE")) G_stage = atoi(getenv("AKUJI_STAGE"));
        enter_stage();
    } else G_mode = 10;
    if (getenv("AKUJI_ENTRIES")) { for (int st = 1; st <= 65; st++) { int e[4]; if (data_stage_entry(st, e)) printf("%d none\n", st); else printf("%d %d %d %d %d\n", st, e[0], e[1], e[2], e[3]); } return 0; }   /* test: the debug menu's stage entry table */
    if (getenv("AKUJI_DBG")) {                       /* test: debug menu unlocked; value lists the overlays to switch on: inv,fly,fps,cpu,xy */
        const char *d = getenv("AKUJI_DBG"); G_dbg_unlocked = 1;
        G_dbg_invuln = strstr(d, "inv") != NULL; G_dbg_fly = strstr(d, "fly") != NULL; G_dbg_fps = strstr(d, "fps") != NULL;
        G_dbg_cpu = strstr(d, "cpu") != NULL; G_dbg_coords = strstr(d, "xy") != NULL; G_dbg_fps10 = 600; G_dbg_cpu_pct = 41; G_dbg_cpu_max = 77;
    }
    if (getenv("AKUJI_END")) { if (!getenv("AKUJI_GAME")) { new_game(); enter_stage(); } reset_world(0); ending_begin(); }
    if (getenv("AKUJI_MSG")) { extern void msg_test_start(const char *); msg_test_start(getenv("AKUJI_MSG")); }
    if (getenv("AKUJI_SHEET")) {             /* AKUJI_SHEET=file.ppm: tile sheet of layer 0 (transparent = magenta) */
        extern Image *SURF[32]; extern Layer LAY[3]; Image *im = SURF[LAY[0].surf];
        FILE *f = fopen(getenv("AKUJI_SHEET"), "wb"); fprintf(f, "P6\n%d %d\n255\n", im->w, im->h);
        for (int i = 0; i < im->w * im->h; i++) { uint16_t c = im->px[i]; fputc(((c >> 11) & 31) << 3, f); fputc(((c >> 5) & 63) << 2, f); fputc((c & 31) << 3, f); }
        fclose(f);
    }
    if (getenv("AKUJI_TYPES")) {             /* list object types whose collision flag [0xf8] is non-zero (1 = platform, 2 = wall) */
        extern int32_t FUN_004610c4(int32_t, int32_t, int32_t, int32_t);
        for (int t = 1; t < 100; t++) { int s = FUN_004610c4(2, t, 0, 0); if (s < 0) continue;
            fprintf(stderr, "type %2d solid=%d box %dx%d mg %d,%d / tile mg %d,%d\n", t, O[s][0xf8 / 4], O[s][0x98 / 4], O[s][0x9c / 4], O[s][0xa8 / 4], O[s][0xac / 4], O[s][0xa0 / 4], O[s][0xa4 / 4]);
            O[s][2] = 0; }
    }
    if (getenv("AKUJI_LAYERS")) {            /* layers of the current stage: size, sheet, how many tiles use ids 7/17/15/63/75 (animated) */
        extern Image *SURF[32]; extern int nstage;
        for (int l = 0; l < 3; l++) { int a = 0; if (LAY[l].t) for (int i = 0; i < LAY[l].w * LAY[l].h; i++) { int v = LAY[l].t[i]; if (v == 7 || v == 17 || v == 15 || v == 63 || v == 75) a++; }
            fprintf(stderr, "stage %d layer %d: %dx%d surf %d anim-ids %d\n", G_stage, l, LAY[l].w, LAY[l].h, LAY[l].surf, a); }
    }
    if (getenv("AKUJI_BLANKTILES")) {        /* tile ids used by the map whose sheet cell is entirely transparent (black) */
        extern Image *SURF[32]; Image *im = SURF[LAY[0].surf]; int cnt[1024] = {0};
        for (int i = 0; i < LAY[0].w * LAY[0].h; i++) if (LAY[0].t[i] < 1024) cnt[LAY[0].t[i]]++;
        fprintf(stderr, "stage %d blank tiles:", G_stage);
        for (int id = 0; id < 1024; id++) if (cnt[id]) { int sx = (id % LAY[0].sheetcols) * LAY[0].tw, sy = (id / LAY[0].sheetcols) * LAY[0].th, blank = 1;
            if (sy + LAY[0].th > im->h) blank = 2; else for (int y = 0; y < LAY[0].th && blank == 1; y++) for (int x = 0; x < LAY[0].tw; x++) if (im->px[(sy + y) * im->w + sx + x]) { blank = 0; break; }
            if (blank) fprintf(stderr, " %d(x%d%s)", id, cnt[id], blank == 2 ? ",off-sheet" : ""); }
        fprintf(stderr, "\n");
    }
    if (getenv("AKUJI_CONSTS")) fprintf(stderr, "consts: 459d98=%.6f 464420=%.6f 464424=%.6f\n", Vf(0x459d98), Vf(0x464420), Vf(0x464424));
    if (getenv("AKUJI_TILES")) {             /* AKUJI_TILES=x0,y0,x1,y1: tile ids of the three layers */
        int x0, y0, x1, y1; extern Layer LAY[3];
        if (sscanf(getenv("AKUJI_TILES"), "%d,%d,%d,%d", &x0, &y0, &x1, &y1) == 4)
            for (int l = 0; l < 3; l++) { fprintf(stderr, "layer %d (%dx%d) solid>=%d\n", l, LAY[l].w, LAY[l].h, G_solid);
                for (int y = y0; y <= y1; y++) { fprintf(stderr, "%3d:", y);
                    for (int x = x0; x <= x1; x++) fprintf(stderr, " %3d", (x < 0 || y < 0 || x >= LAY[l].w || y >= LAY[l].h) ? -1 : LAY[l].t[y * LAY[l].w + x]);
                    fprintf(stderr, "\n"); } }
    }
    int n = atoi(argv[2]);
    for (int i = 0; i < n && (G_mode != 999 || getenv("AKUJI_FUZZMENU")); i++) {
        if (G_mode == 999) G_mode = 10;                         /* test: the menu fuzz picked EXIT; start over at the title */
        if (getenv("AKUJI_HEAP") && i % atoi(getenv("AKUJI_HEAP")) == 0) { extern uint32_t vm_heap_used(void); { long rss = 0; FILE *sm = fopen("/proc/self/statm", "r"); if (sm) { long a; if (fscanf(sm, "%ld %ld", &a, &rss) != 2) rss = 0; fclose(sm); } fprintf(stderr, "heap f=%d mode=%x stage=%d used=%u rss_kb=%ld\n", i, G_mode, G_stage, vm_heap_used(), rss * 4); } }
        if (getenv("AKUJI_KILL") && i == atoi(getenv("AKUJI_KILL"))) { O[0][8] = 10; O[0][0x12] = 0; }
        uint32_t keys_now = plat_keys();
        static int wallchk = -1;
        if (wallchk < 0) wallchk = getenv("AKUJI_WALLS") != NULL;
        game_frame(keys_now); music_frame();
        if (wallchk) diag_frame(keys_now, i);
        {   /* AKUJI_BLIP: one-frame flashes (a frame differs from both neighbours that are equal to each other) */
            static int bl = -1; static uint16_t *f1, *f2; static int blips;
            if (bl < 0) bl = getenv("AKUJI_BLIP") != NULL;
            if (bl) { if (!f1) { f1 = calloc(320 * 240, 2); f2 = calloc(320 * 240, 2); }
                int n = 0, x0 = 999, y0 = 999, x1 = -1, y1 = -1;
                if (i >= 2) for (int k = 0; k < 320 * 240; k++) if (gfx_fb[k] != f1[k] && f1[k] != f2[k] && gfx_fb[k] == f2[k]) { n++; int x = k % 320, y = k / 320; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
                if (n >= 60 && blips < 12 && i > 60) { blips++; fprintf(stderr, "blip f=%d (frame %d was different): %d px in x %d-%d y %d-%d\n", i, i - 1, n, x0, x1, y0, y1); }
                memcpy(f2, f1, 320 * 240 * 2); memcpy(f1, gfx_fb, 320 * 240 * 2); }
        }
        if (getenv("AKUJI_OBJS") && i == atoi(getenv("AKUJI_OBJS"))) fprintf(stderr, "cam %d,%d\n", (LI[0][0] - 0x10000) >> 5, (LI[0][1] - 0x10000) >> 5);
        if (getenv("AKUJI_OBJS") && i == atoi(getenv("AKUJI_OBJS"))) for (int k = 0; k < 256; k++) if (O[k][2]) fprintf(stderr, "obj %3d on=%d type=%d/%d st=%d x=%d y=%d (px %d,%d) sz %d,%d box %d,%d mg %d,%d solid %d\n", k, O[k][2], O[k][3], O[k][6], O[k][8], O[k][0x1e], O[k][0x1f], O[k][0x1e] >> 5, O[k][0x1f] >> 5, O[k][0x1a], O[k][0x1b], O[k][0x98/4], O[k][0x9c/4], O[k][0xa8/4], O[k][0xac/4], O[k][0xf8/4]);
        if (getenv("AKUJI_WTRACE")) {            /* world-space player and type-21 platforms: frame, player x,y (px), cam, then platform x,y */
            int cx = (LI[0][0] - 0x10000) >> 5, cy = (LI[0][1] - 0x10000) >> 5;
            fprintf(stderr, "w %d P(%.2f,%.2f) st=%d vx=%d vy=%d", i, cx + (O[0][0x1e] - 0x10000) / 32.0, cy + (O[0][0x1f] - 0x10000) / 32.0, O[0][8], O[0][0x20], O[0][0x21]);
            for (int k = 33; k < 256; k++) if (O[k][2] && O[k][3] == 21) fprintf(stderr, "  plat%d(%.2f,%.2f)", k, cx + (O[k][0x1e] - 0x10000) / 32.0, cy + (O[k][0x1f] - 0x10000) / 32.0);
            fprintf(stderr, "\n");
        }
        if (getenv("AKUJI_PBOX") && i == atoi(getenv("AKUJI_PBOX"))) fprintf(stderr, "player: box %d,%d objmg %d,%d tilemg %d,%d wrap %d,%d\n", O[0][0x98/4], O[0][0x9c/4], O[0][0xa8/4], O[0][0xac/4], O[0][0xa0/4], O[0][0xa4/4], O[0][0xfc/4], O[0][0x100/4]);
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

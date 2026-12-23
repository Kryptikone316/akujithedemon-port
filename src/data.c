/* Akuji port: data loading (stage table, surfaces, sprite cells, tile maps, events) */
#include "game.h"
#include <ctype.h>

int32_t O[NOBJ][65];
uint8_t SAVE[0x11e4];
int32_t STG[NSTAGE][19]; int nstage;
Ev *EV; int nev;
Layer LAY[3]; int32_t LI[3][8];
Cell *CELL; int ncell;
Image *SURF[32]; char SURFNAME[32][64];
Spr SPR[256];
int G_mode, G_solid = 0x32, G_deadtile = 0x1d, G_stage, G_group;
int G_input[16];
char G_dir[512];

uint8_t *tbl(uint32_t slot) { return vm_ptr(vm_slot(slot)); }

static char *rdfile(const char *rel, long *len)
{
    char p[640]; snprintf(p, sizeof p, "%s/%s", G_dir, rel);
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc(n + 1); if (fread(b, 1, n, f) != (size_t)n) { fclose(f); free(b); return NULL; }
    fclose(f); b[n] = 0; if (len) *len = n; return b;
}

/* split one line on commas into trimmed fields; returns count */
static int split(char *line, char **out, int max)
{
    int n = 0; char *p = line;
    while (n < max) {
        out[n++] = p;
        char *c = strchr(p, ',');
        if (!c) break;
        *c = 0; p = c + 1;
    }
    for (int i = 0; i < n; i++) { while (*out[i] && isspace((unsigned char)*out[i])) out[i]++;
        char *e = out[i] + strlen(out[i]); while (e > out[i] && isspace((unsigned char)e[-1])) *--e = 0; }
    return n;
}
static int num(const char *s) { return *s ? atoi(s) : 0; }

int data_init(const char *dir)
{
    snprintf(G_dir, sizeof G_dir, "%s", dir);
    char p[640]; snprintf(p, sizeof p, "%s/bmp.qda", dir);
    if (qda_open(p)) { fprintf(stderr, "cannot open bmp.qda\n"); return -1; }
    snprintf(p, sizeof p, "%s/akuji.exe", dir);
    if (vm_load_exe(p)) { fprintf(stderr, "cannot read akuji.exe\n"); return -1; }
    char *t = rdfile("data/stage.dat", NULL); if (!t) { fprintf(stderr, "no stage.dat\n"); return -1; }
    nstage = 0;
    for (char *ln = strtok(t, "\n"); ln && nstage < NSTAGE; ln = strtok(NULL, "\n")) {
        char *f[20]; int n = split(ln, f, 20); if (n < 16) continue;
        int32_t *s = STG[nstage++]; memset(s, 0, sizeof STG[0]);
        for (int i = 0; i < 8; i++) s[i] = num(f[i]);
        s[0xb] = num(f[8]); s[0xc] = num(f[9]); s[0xd] = num(f[10]);
        s[0xe] = num(f[11]); s[0xf] = num(f[12]); s[0x10] = num(f[13]); s[0x11] = num(f[14]); s[0x12] = num(f[15]);
    }
    free(t);
    return 0;
}

static void load_surf(int no)
{
    char rel[64]; snprintf(rel, sizeof rel, "data/surf%03d.dat", no);
    char *t = rdfile(rel, NULL); if (!t) return;
    for (int i = 0; i < 32; i++) { SURF[i] = NULL; SURFNAME[i][0] = 0; }
    int k = 0;
    for (char *ln = strtok(t, "\n"); ln && k < 32; ln = strtok(NULL, "\n")) {
        char *f[4]; int n = split(ln, f, 4); if (n < 1 || !*f[0]) continue;
        snprintf(SURFNAME[k], 64, "%s", f[0]);
        SURF[k] = qda_image(f[0]);
        k++;
    }
    free(t);
}

static void load_spr(int no)
{
    char rel[64]; snprintf(rel, sizeof rel, "data/spr%03d.dat", no);
    char *t = rdfile(rel, NULL); if (!t) return;
    free(CELL); CELL = calloc(8192, sizeof(Cell)); ncell = 0;
    for (char *ln = strtok(t, "\n"); ln; ln = strtok(NULL, "\n")) {
        char *f[8]; int n = split(ln, f, 8); if (n < 7) continue;
        int sf = num(f[0]), cw = num(f[1]), ch = num(f[2]), cols = num(f[3]), rows = num(f[4]), x0 = num(f[5]), y0 = num(f[6]);
        for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++) {
            if (ncell >= 8192) break;
            CELL[ncell++] = (Cell){ sf, x0 + c * cw, y0 + r * ch, cw, ch };
        }
    }
    free(t);
}

static void load_map(int l, int no, int surf)
{
    free(LAY[l].t); LAY[l].t = NULL;
    if (no < 0) return;
    char rel[64]; snprintf(rel, sizeof rel, "map/%03d.map", no);
    long n; uint8_t *b = (uint8_t *)rdfile(rel, &n); if (!b || n < 24) { free(b); return; }
    uint32_t h[6]; memcpy(h, b, 24);
    Layer *y = &LAY[l]; y->w = h[0]; y->h = h[1]; y->tw = h[2]; y->th = h[3]; y->sheetcols = h[4]; y->sheetrows = h[5];
    y->t = malloc((size_t)y->w * y->h * 2); memcpy(y->t, b + 24, (size_t)y->w * y->h * 2); free(b);
    y->surf = surf;
    LI[l][4] = y->tw; LI[l][5] = y->th; LI[l][6] = y->w; LI[l][7] = y->h;
}

static void load_ev(int no)
{
    char rel[64]; snprintf(rel, sizeof rel, "data/ev%03d.dat", no);
    char *t = rdfile(rel, NULL);
    free(EV); EV = NULL; nev = 0;
    if (!t) return;
    int cap = 0;
    for (char *ln = strtok(t, "\n"); ln; ln = strtok(NULL, "\n")) {
        char *f[8]; int n = split(ln, f, 8); if (n < 6) continue;
        if (nev == cap) { cap = cap ? cap * 2 : 64; EV = realloc(EV, cap * sizeof(Ev)); }
        Ev *e = &EV[nev++]; memset(e, 0, sizeof *e);
        e->kind = num(f[0]); e->flagA = num(f[1]); e->flagB = num(f[2]); e->x = num(f[3]); e->y = num(f[4]);
        snprintf(e->spec, sizeof e->spec, "%s", f[5]);
        if (n >= 7) snprintf(e->param, sizeof e->param, "%s", f[6]);
        e->obj = -1;
    }
    free(t);
}

void stage_enter(int n)
{
    G_stage = n;
    int32_t *s = STG[n];
    load_surf(s[0]);
    load_spr(s[1]);
    for (int l = 0; l < 3; l++) load_map(l, s[2 + l], s[5 + l]);
    load_ev(n);
    G_group = s[0x12];
    /* area group sets the deadly tile and the solid threshold (FUN_004645b0) */
    G_deadtile = 0x1d;
    switch (G_group) { case 1: case 2: case 4: G_solid = 0x32; break; case 3: case 6: case 7: case 8: G_solid = 0x3c; break;
                       case 5: G_solid = 0x46; break; case 9: G_solid = 0x50; G_deadtile = 1000; break; default: break; }
}

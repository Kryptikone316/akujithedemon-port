/* Akuji port: data loading (stage table, surfaces, sprite cells, tile maps, events) into the VM mirror */
#include "game.h"
#include <ctype.h>
#include "overlay.h"
#include "lang.h"

Layer LAY[3];
Cell *CELL; int ncell;
Image *SURF[32]; char SURFNAME[32][64];
int nstage, nev;
char G_dir[512];

static char *rdfile(const char *rel, long *len)
{
    char p[640]; snprintf(p, sizeof p, "%s/%s", G_dir, rel);
    FILE *f = ci_fopen(p, "rb"); if (!f) return NULL;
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
    if (G_ovl_path) ovl_load(G_ovl_path);
    ovl_apply_exe(); fprintf(stderr, "akuji: %s\n", ovl_status());
    /* variables the original sets up at start-up */
    Vi(SL(0x46cce0)) = EV_BASE;
    Vi(SL(0x46d35c)) = 0x530000;
    Vi(SL(0x46cb6c)) = 0x532000;      /* iris fade object (mirror of the original's) */
    Vi(SL(0x46ce38)) = 0x532200;      /* main form: only read through for sound handles */
    Vi(0x532010) = 4;
    for (int l = 0; l < 3; l++) Vi(SL(0x46cdec) + l * 4) = 0x531000 + l * 0x100;
    char *t = rdfile("data/stage.dat", NULL); if (!t) { fprintf(stderr, "no stage.dat\n"); return -1; }
    nstage = 0;
    for (char *ln = strtok(t, "\n"); ln && nstage < 100; ln = strtok(NULL, "\n")) {
        char *f[20]; int n = split(ln, f, 20); if (n < 16) continue;
        int32_t *s = STG[nstage++];
        for (int i = 0; i < 19; i++) s[i] = 0;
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
    nev = 0; Vi(EV_BASE - 4) = 0;
    if (!t) return;
    for (char *ln = strtok(t, "\n"); ln && nev < 400; ln = strtok(NULL, "\n")) {
        char *f[8]; int n = split(ln, f, 8); if (n < 6) continue;
        Ev *e = (Ev *)VMP(EV_BASE + nev * 0x24); memset(e, 0, sizeof *e);
        e->kind = num(f[0]); e->flagA = num(f[1]); e->flagB = num(f[2]); e->x = num(f[3]); e->y = num(f[4]);
        e->spec = vm_str_new(f[5]); e->param = vm_str_new(n >= 7 ? f[6] : "");
        e->obj = -1; nev++;
    }
    Vi(EV_BASE - 4) = nev;
    free(t);
}

/* debug menu stage select: where the original puts the player when a door leads to stage n (the first "enter stage" command of any ev file:
 * stage, player tile x/y, camera tile x/y; tiles are 32 px). Stage 1 is the new-game start. Returns 0 on success. */
int data_stage_entry(int stage, int out[4])
{
    static int ready, have[66], tab[66][4];
    if (!ready) {
        ready = 1;
        for (int no = 1; no <= 65; no++) {
            char rel[64]; snprintf(rel, sizeof rel, "data/ev%03d.dat", no);
            char *t = rdfile(rel, NULL); if (!t) continue;
            for (char *p = t; (p = strstr(p, "-00-")) != NULL; p += 4) {
                if (p - t < 4 || !(p[-1] >= '0' && p[-1] <= '9')) continue;
                int st, x, y, cx, cy;
                if (sscanf(p + 4, "%4d-%4d-%4d-%4d-%4d", &st, &x, &y, &cx, &cy) == 5 && st >= 1 && st <= 65 && !have[st]) {
                    have[st] = 1; tab[st][0] = x * 32 + 0x10; tab[st][1] = y * 32 + 0x13; tab[st][2] = cx * 32; tab[st][3] = cy * 32;
                }
            }
            free(t);
        }
        have[1] = 1; tab[1][0] = 0x60; tab[1][1] = 0x73; tab[1][2] = 0; tab[1][3] = 0x1c0;
    }
    if (stage < 1 || stage > 65 || !have[stage]) return -1;
    for (int k = 0; k < 4; k++) out[k] = tab[stage][k];
    return 0;
}

/* tkNNN.dat: one message per line, kept as a Delphi dynamic array of strings (length at -4) in the variable SL(0x46d1c8) */
static void load_tk(int no)
{
    char rel[64]; snprintf(rel, sizeof rel, "data/tk%03d.dat", no);
    long len; char *t = NULL; { const char *o = ovl_tk(no, &len); if (o) { t = malloc(len + 1); memcpy(t, o, len); t[len] = 0; } }
    if (!t) t = rdfile(rel, &len);
    int n = 0; if (t) { for (long i = 0; i < len; i++) if (t[i] == '\n') n++; if (len && t[len - 1] != '\n') n++; }
    uint32_t arr = vm_alloc(4 * (n + 2) + 16) + 8; Vi(arr - 4) = n;
    int k = 0; char *p = t;
    while (p && k < n) {
        char *e = strchr(p, '\n'); size_t l = e ? (size_t)(e - p) : strlen(p);
        char *line = malloc(l * 3 + 8); memcpy(line, p, l); line[l] = 0; if (l && line[l - 1] == '\r') line[l - 1] = 0;
        const char *tr = lang_tk(no, k);                                   /* a translation pack wins */
        if (tr) { free(line); line = strdup(tr); }
        else { char *u = malloc(strlen(line) * 3 + 8); sjis_to_utf8(line, u, strlen(line) * 3 + 8); free(line); line = u; }   /* the Japanese originals */
        Vi(arr + 4 * k++) = vm_str_new(line); free(line);
        p = e ? e + 1 : NULL;
    }
    Vi(SL(0x46d1c8)) = arr; free(t);
}


void stage_enter(int n)
{
    int32_t *s = STG[n];
    load_surf(s[0]);
    load_spr(s[1]);
    for (int l = 0; l < 3; l++) load_map(l, s[2 + l], s[5 + l]);
    load_ev(n);
    load_tk(n);
}

/* FUN_0044db5c: tile at (x,y) of a layer (layer handles are the tags set in data_init) */
int32_t FUN_0044db5c(int32_t layer, int32_t x, int32_t y)
{
    Layer *y_ = &LAY[(layer - 0x531000) / 0x100];
    if (!y_->t || x < 0 || y < 0 || x >= y_->w || y >= y_->h) return 0;
    return y_->t[y * y_->w + x];
}

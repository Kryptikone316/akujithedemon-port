/* Akuji port: object pool, spawning, per-frame dispatcher, sprite store and drawing */
#include "game.h"
#include <math.h>

/* ---- type table access (rows of 0x48 bytes in the exe's data segment) ---- */
static int32_t TT(int type, int k) { return vm_i32(vm_slot(0x46d364) + type * 0x48 + k * 4); }

/* ---- tile animations (area group): FUN_004645b0 / FUN_0044e2c0 ---- */
typedef struct { int tile, cur, cnt, timer; struct { int dur, sx, sy; } f[6]; } TileAnim;
static TileAnim TA[2]; static int nTA;
static int ov_on[1024], ov_x[1024], ov_y[1024];

static void anim_add(int tile, int sx, const int *ys, int n)
{
    TileAnim *a = &TA[nTA++]; memset(a, 0, sizeof *a); a->tile = tile; a->cnt = n;
    for (int i = 0; i < n; i++) { a->f[i].dur = 8; a->f[i].sx = sx; a->f[i].sy = ys[i]; }
}
void anim_setup(int group)
{
    static const int y4[] = {0xe0, 0x100, 0x120, 0x100}, y5[] = {0xa0, 0xc0, 0xe0, 0x100, 0x120}, y3[] = {0x60, 0x80, 0xa0, 0x80};
    nTA = 0; memset(ov_on, 0, sizeof ov_on);
    switch (group) {
    case 1: anim_add(7, 0, y4, 4); anim_add(0x11, 0x20, y4, 4); break;
    case 2: anim_add(0x4b, 0xe0, y5, 5); break;
    case 3: anim_add(0x11, 0x20, y4, 4); anim_add(7, 0, y4, 4); break;
    case 4: anim_add(0xf, 0x20, y5, 5); anim_add(0x3f, 0xc0, y3, 4); break;
    }
}
static void anim_step(void)
{
    for (int i = 0; i < nTA; i++) {
        TileAnim *a = &TA[i];
        if (--a->timer < 1) {
            ov_on[a->tile] = 1; ov_x[a->tile] = a->f[a->cur].sx; ov_y[a->tile] = a->f[a->cur].sy;
            a->timer = a->f[a->cur].dur;
            if (++a->cur >= a->cnt) a->cur = 0;
        }
    }
}

/* ---- sprite store ---- */
static int cell_w(int img) { return (img >= 0 && img < ncell) ? CELL[img].w : 0; }
static int cell_h(int img) { return (img >= 0 && img < ncell) ? CELL[img].h : 0; }

/* FUN_004610c4: allocate an object; kind 0 = player slot, 1 = enemy slots 1..0x20, 2 = effects 0x21..0x120 */
int spawn(int kind, int type, int x, int y)
{
    int lo = 0, hi = 0;
    if (kind == 0) { lo = 0; hi = 0; } else if (kind == 1) { lo = 1; hi = 0x20; } else { lo = 0x21; hi = 0x120; }
    int s;
    for (s = lo; s <= hi; s++) if (!(O[s][2] & 0xff)) break;
    if (s > hi) return -1;
    int32_t *o = O[s];
    o[0] = s; o[1] = 0; o[2] = 1; o[3] = type;
    for (int i = 0; i < 10; i++) { o[i + 8] = 0; o[i + 0x12] = 0; }
    o[5] = o[6] = o[7] = 0; o[4] = -1; o[0x2e] = -1;
    o[0x1e] = x + POS_BIAS; o[0x1f] = y + POS_BIAS; o[0x20] = o[0x21] = 0;
    o[0x23] = 1; o[0x24] = 1; o[0x22] = 0; o[0x25] = 1; o[0x1c] = o[0x1d] = 0; o[0x2c] = o[0x2d] = 0; o[0x26] = o[0x27] = 0;
    /* fields that the original leaves from the previous occupant keep their old values, as in the original */
    o[5] = TT(type, 0); o[0x24] = TT(type, 1); o[0x23] = TT(type, 2);
    static const int idx[] = {0x32, 0x33, 0x34, 0x35, 0x37, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40};
    static const int col[] = {3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17};
    for (int i = 0; i < 14; i++) o[idx[i]] = TT(type, col[i]);
    if (TT(type, 0) == -1) return s;
    for (int i = 0; i < 256; i++) if (SPR[i].z == 0) { SPR[i].z = 1; SPR[i].img = 0; SPR[i].vis = 0; o[4] = i; return s; }
    o[2] = 0;
    return -1;
}

/* FUN_00461400: remove an object (killed != 0 when it was destroyed rather than despawned) */
void obj_free(int32_t *o, int killed)
{
    int evi = o[0xb8 / 4];
    if (evi != -1 && evi >= 0 && evi < nev) {
        Ev *e = &EV[evi];
        if (e->kind == 7 && killed) { /* FUN_00454ef4(evi,4): text box, handled by the event module */ }
        if (e->kind == 5 && killed) FLAG(atoi(e->param)) = 1;
        e->live = 0;
    }
    o[2] = 0; o[0x8c / 4] = 0; o[0x90 / 4] = 0;
    if (o[4] != -1) { SPR[o[4]].vis = 0; SPR[o[4]].z = 0; }
}

/* ---- events -> objects: FUN_00454790 ---- */
static int spec_int(const char *s, int pos1, int len)   /* StrToInt(Copy(s,pos1,len)) */
{
    char b[16]; int n = (int)strlen(s), k = 0;
    for (int i = pos1 - 1; i < pos1 - 1 + len && i < n && k < 15; i++) b[k++] = s[i];
    b[k] = 0; return atoi(b);
}
void ev_spawn(void)
{
    int camx = (LI[0][0] >> 5) - 0x800, camy = (LI[0][1] >> 5) - 0x800;
    int tw = LI[0][4], th = LI[0][5];
    if (!tw || !th) return;
    int cx = camx / tw, cy = camy / th;
    for (int i = 0; i < nev; i++) {
        Ev *e = &EV[i];
        int in = (cx - 2 < e->x && e->x < cx + 0xc && cy - 2 < e->y && (float)e->y < (float)cy + 7.5f + 2.0f);
        if (in || e->kind == 4) {
            if (e->flagA == 0 || FLAG(e->flagA) != 0) {
                if (e->flagB == 0 || FLAG(e->flagB) != 1) {
                    if (!e->spawned && !e->live) {
                        int py = (e->y * th - camy) * 0x20 + 0x200;
                        int type = spec_int(e->spec, 1, 4);
                        int px = (e->x * tw - camx) * 0x20 + 0x200;
                        int s = spawn(2, type, px, py);
                        e->spawned = 1; e->live = 1; e->obj = s;
                        if (s < 0) continue;
                        int32_t *o = O[s];
                        if (o[3] == 0x14) { o[0x26] = 0x20; o[0x27] = 0x20; }
                        o[0xb8 / 4] = i;
                        char m = strlen(e->spec) > 5 ? e->spec[5] : 0;
                        if (m == '/') {                      /* flag-gated state: 0016-/-1036-002 */
                            int f = spec_int(e->spec, 8, 4);
                            if (FLAG(f) == 1) o[8] = spec_int(e->spec, 13, 3);
                        } else if (m == 'A') {
                            o[6] = spec_int(e->spec, 8, 4);
                        } else if (m == 'M') {
                            o[8] = spec_int(e->spec, 8, 1); o[9] = spec_int(e->spec, 10, 4); o[0x22] = spec_int(e->spec, 15, 2) << 3;
                        } else if (m == 'R') {
                            o[0x22] = spec_int(e->spec, 8, 2); o[9] = spec_int(e->spec, 11, 3);
                        } else if (m == 'J') {
                            o[0x1e] += spec_int(e->spec, 8, 4) * 0x20; o[0x1f] += spec_int(e->spec, 13, 4) * 0x20;
                        }
                        if (e->kind == 4) { /* FUN_00454ef4(i,4): open a text box - handled by the event module */ }
                    }
                } else {
                    e->kind = -1; e->x = -32; e->y = -32;
                    if (e->live && e->obj >= 0) obj_free(O[e->obj], 0);
                }
            }
        } else if (!e->live) e->spawned = 0;
    }
}

/* ---- per-frame object update ---- */
typedef void (*UpdFn)(int32_t *);
static int G_signimg;
static void upd_sign(int32_t *o) { (void)o; o[5] = G_signimg; }
static UpdFn UPD[0x51];
void world_init(void)
{
    memset(UPD, 0, sizeof UPD);
    UPD[1] = player_update;
    UPD[0x10] = upd_sign;
}

void hud_step(void);
static int32_t frame_no;
void frame_update(void)
{
    frame_no++;
    G_signimg = vm_i32(vm_slot(0x46d054));
    anim_step();
    hud_step();
    for (int i = 0; i < NSLOT; i++) {
        int32_t *o = O[i];
        if (!(o[2] & 0xff)) continue;
        if (o[0x34] == 0) { o[0x1e] += LI[0][2]; o[0x1f] += LI[0][3]; }
        if (o[3] >= 0 && o[3] <= 0x50 && UPD[o[3]]) UPD[o[3]](o);
        if (o[4] != -1 && (o[2] & 0xff)) {
            Spr *sp = &SPR[o[4]];
            sp->vis = (o[0x1d] & 1) == 0 ? (uint8_t)o[0x25] : 0;
            sp->img = o[5];
            if (sp->vis) { o[0x26] = cell_w(sp->img); o[0x27] = cell_h(sp->img); }
            sp->x = (o[0x1e] / 32) - 0x800 - o[0x26] / 2;
            sp->y = (o[0x1f] / 32) - 0x800 - o[0x27] / 2;
            if (o[0x23] == -1) { int z = sp->y; if (z < 1) z = 1; if (z > 0xf0) z = 0xf0; sp->z = z; } else sp->z = o[0x23];
        }
        if (G_mode != 0x82 && G_mode != 0x8c) { if (o[0x1c]) o[0x1c]--; if (o[0x1d]) o[0x1d]--; }
        if (G_mode == 0x3c) {
            double hw = o[0x26] / 2, hh = o[0x27] / 2;
            o[0x28] = (int)lrint(hw * o[0x3a] / 100.0f); o[0x29] = (int)lrint(hh * o[0x3b] / 100.0f);
            o[0x2a] = (int)lrint(hw * o[0x3c] / 100.0f); o[0x2b] = (int)lrint(hh * o[0x3d] / 100.0f);
        }
    }
}

/* ---- drawing ---- */
static void draw_layer(int l)
{
    Layer *y = &LAY[l]; if (!y->t || !SURF[y->surf]) return;
    Image *im = SURF[y->surf];
    int cx = (LI[l][0] >> 5) - 0x800, cy = (LI[l][1] >> 5) - 0x800;
    int tw = y->tw, th = y->th;
    int fx = ((cx % tw) + tw) % tw, fy = ((cy % th) + th) % th;
    int tx0 = (int)floor((double)cx / tw), ty0 = (int)floor((double)cy / th);
    for (int ty = 0; ty * th - fy < 240; ty++) for (int tx = 0; tx * tw - fx < 320; tx++) {
        int mx = (((tx0 + tx) % y->w) + y->w) % y->w, my = (((ty0 + ty) % y->h) + y->h) % y->h;
        uint16_t id = y->t[my * y->w + mx];
        if (id == 0xffff) continue;
        int sx = (id % y->sheetcols) * tw, sy = (id / y->sheetcols) * th;
        if (l == 0 && id < 1024 && ov_on[id]) { sx = ov_x[id]; sy = ov_y[id]; }
        gfx_blit(im, sx, sy, tw, th, tx * tw - fx, ty * th - fy, 1);
    }
}

void hud_draw(void);
void frame_draw(void)
{
    gfx_clear(0);
    for (int l = 2; l >= 0; l--) draw_layer(l);                 /* order refined later */
    for (int z = 1; z <= 0xf0; z++)
        for (int i = 255; i >= 0; i--) {
            Spr *s = &SPR[i];
            if (s->z != z || !s->vis || s->img < 0 || s->img >= ncell) continue;
            Cell *c = &CELL[s->img]; if (!SURF[c->surf]) continue;
            gfx_blit(SURF[c->surf], c->x, c->y, c->w, c->h, s->x, s->y, 1);
        }
    hud_draw();
}

/* Akuji port: per-frame object dispatcher (FUN_004608bc), event->object spawning (FUN_00454790), sprite store, drawing */
#include "vmcode.h"
#include "objs.h"
#include <math.h>

void obj_update(int32_t type, int32_t o);

/* integer helpers: the handheld has no usable FPU, so the game logic avoids floating point */
static int floor_div(int a, int b) { int q = a / b; return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q; }
static int pct_round(int n, int pct)                /* round(n * pct / 100), halves to even */
{
    int v = n * pct, neg = v < 0; if (neg) v = -v;
    int q = v / 100, r = v % 100;
    if (r > 50 || (r == 50 && (q & 1))) q++;
    return neg ? -q : q;
}

/* ---- tile animations (area group): FUN_004645b0 / FUN_0044e2c0 ---- */
typedef struct { int tile, cur, cnt, timer; struct { int dur, sx, sy; } f[6]; } TileAnim;
static TileAnim TA[2]; static int nTA;
static int ov_on[1024], ov_x[1024], ov_y[1024];
static void anim_add(int tile, int sy, const int *xs, int n)
{
    TileAnim *a = &TA[nTA++]; memset(a, 0, sizeof *a); a->tile = tile; a->cnt = n;
    for (int i = 0; i < n; i++) { a->f[i].dur = 8; a->f[i].sx = xs[i]; a->f[i].sy = sy;   /* the frames run along a sheet row: the varying value is x, the fixed one is y */ }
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

/* ---- library functions of the original that the generated code calls ---- */
int32_t FUN_0044cfb8(int32_t store, int32_t idx) { (void)store; return (int32_t)SPRP(idx); }
static int cell_w(int img) { return (img >= 0 && img < ncell) ? CELL[img].w : 0; }
static int cell_h(int img) { return (img >= 0 && img < ncell) ? CELL[img].h : 0; }
int32_t FUN_0044cf1c(int32_t s) { return cell_w(Vi(s + 0x1c)); }
int32_t FUN_0044cf68(int32_t s) { return cell_h(Vi(s + 0x1c)); }
int32_t FUN_00450fd8(int32_t snd, int32_t id, int32_t flag) { (void)snd; (void)flag; extern void sound_play(int); sound_play(id); return 0; }
static uint32_t rnd_seed = 0x2f6e2b1;
int32_t FUN_00402ac4(int32_t n) { rnd_seed = rnd_seed * 0x08088405u + 1; return (int32_t)(((uint64_t)rnd_seed * (uint32_t)n) >> 32); }
int32_t FUN_00451354(int32_t a, int32_t b, int32_t mx, int32_t my)
{
    int32_t *p = (int32_t *)VMP(a), *q = (int32_t *)VMP(b);
    return (p[0] - q[0] < (q[2] - q[0]) - mx) && (q[0] - p[0] < (p[2] - p[0]) - mx) &&
           (p[1] - q[1] < (q[3] - q[1]) - my) && (q[1] - p[1] < (p[3] - p[1]) - my);
}
int32_t FUN_00466e4c(void) { return (INP[0x1c] == 1 && INP[0x20] == 0) || (INP[0x1d] == 1 && INP[0x21] == 0); }

/* ---- event strings (Delphi Copy / StrToInt on VM strings) ---- */
static int spec_int(uint32_t sp, int pos1, int len)
{
    const char *s = vm_str(sp); char b[16]; int n = (int)strlen(s), k = 0;
    for (int i = pos1 - 1; i < pos1 - 1 + len && i < n && k < 15; i++) b[k++] = s[i];
    b[k] = 0; return atoi(b);
}
int32_t FUN_00403eb4(int32_t s, int32_t pos, int32_t len, int32_t out)
{
    const char *c = vm_str(s); char b[64]; int n = (int)strlen(c), k = 0;
    for (int i = pos - 1; i < pos - 1 + len && i < n && k < 63; i++) b[k++] = c[i];
    b[k] = 0; Vi(out) = (int32_t)vm_tmp_str(b); return 0;
}
int32_t FUN_00407fa4(int32_t s) { return s ? atoi(vm_str(s)) : 0; }

/* ---- events -> objects: FUN_00454790 ---- */
void ev_spawn(void)
{
    int camx = (LI[0][0] >> 5) - 0x800, camy = (LI[0][1] >> 5) - 0x800;
    int tw = LI[0][4], th = LI[0][5];
    if (!tw || !th) return;
    int cx = camx / tw, cy = camy / th;
    for (int i = 0; i < nev; i++) {
        Ev *e = EVARR(i);
        int in = (cx - 2 < e->x && e->x < cx + 0xc && cy - 2 < e->y && 2 * e->y < 2 * cy + 19);
        if (in || e->kind == 4) {
            if (e->flagA == 0 || FLAG(e->flagA) != 0) {
                if (e->flagB == 0 || FLAG(e->flagB) != 1) {
                    if (!e->spawned && !e->live) {
                        int py = (e->y * th - camy) * 0x20 + 0x200;
                        int type = spec_int(e->spec, 1, 4);
                        int px = (e->x * tw - camx) * 0x20 + 0x200;
                        int s = FUN_004610c4(2, type, px, py);
                        e->spawned = 1; e->live = 1; e->obj = s;
                        if (s < 0) continue;
                        int32_t *o = O[s];
                        if (o[3] == 0x14) { o[0x26] = 0x20; o[0x27] = 0x20; }
                        o[0xb8 / 4] = i;
                        const char *sp = vm_str(e->spec); char m = strlen(sp) > 5 ? sp[5] : 0;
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
                        if (e->kind == 4) FUN_00454ef4(i, 4);
                    }
                } else {
                    e->kind = -1; e->x = -32; e->y = -32;
                    if (e->live && e->obj >= 0) FUN_00461400((int32_t)(SL(0x46cb68) + e->obj * 0x104), 0);
                }
            }
        } else if (!e->live) e->spawned = 0;
    }
}

/* ---- per-frame object update: FUN_004608bc ---- */
static int shake_y;
void frame_update(void)
{
    int32_t shown = 0, live = 0;
    anim_step();
    hud_step();
    for (int i = 0; i < NSLOT; i++) {
        int32_t *o = O[i]; int32_t oa = SL(0x46cb68) + i * 0x104;
        if ((o[2] & 0xff) != 1) continue;
        live++;
        if (o[0x34] == 0) { o[0x1e] += LI[0][2]; o[0x1f] += LI[0][3]; }
        if (i == 0 && G_dbg_fly && G_mode == 0x3c) dbg_fly_step(oa); else { if (i == 0) dbg_guard_pre(); obj_update(o[3], oa); if (i == 0) dbg_guard_post(); }
        if (o[4] != -1 && (o[2] & 0xff) == 1) {
            shown++;
            int32_t sp = SPRP(o[4]);
            Vb(sp + 0x3d) = (o[0x1d] & 0x80000001) == 0 ? (uint8_t)o[0x25] : 0;
            Vi(sp + 0x1c) = o[5];
            if (Vb(sp + 0x3d) == 1) { o[0x26] = cell_w(o[5]); o[0x27] = cell_h(o[5]); }
            Vi(sp + 0x2c) = (o[0x1e] / 32 - 0x800) - o[0x26] / 2;
            Vi(sp + 0x30) = (o[0x1f] / 32 - 0x800) - o[0x27] / 2;
            if (o[0x23] == -1) { int z = Vi(sp + 0x30); if (z < 1) z = 1; if (z > 0xf0) z = 0xf0; Vi(sp + 0x34) = z; }
            else Vi(sp + 0x34) = o[0x23];
        }
        if (G_mode != 0x82 && G_mode != 0x8c && G_mode != 0x78) { if (o[0x1c]) o[0x1c]--; if (o[0x1d]) o[0x1d]--; }
        if (G_mode == 0x3c) {
            int hw = o[0x26] / 2, hh = o[0x27] / 2;                       /* hit box insets, in percent of half size (rounded to even, integers only) */
            o[0x28] = pct_round(hw, o[0x3a]); o[0x29] = pct_round(hh, o[0x3b]);
            o[0x2a] = pct_round(hw, o[0x3c]); o[0x2b] = pct_round(hh, o[0x3d]);
            if (i > 0x20 && (o[2] & 0xff) == 1) { FUN_00457880(oa); FUN_00457ab4(oa); }
            if (o[3] == 0x44 && o[8] == 3 && (o[2] & 0xff) == 1) FUN_00457880(oa);
            if ((o[2] & 0xff) == 1 && o[0x39] == 1 && (FUN_004580bc(oa, 4) & 0xff) == 1) FUN_00461400(oa, 0);
        }
    }
    Vi(SL(0x46d20c)) = live; Vi(SL(0x46d210)) = shown;
    shake_y = 0;
    if (Vb(SL(0x46d314)) == 1) {                                    /* screen shake (boss defeat): layers and sprites jolt up and down */
        int32_t *t = (int32_t *)VMP(SL(0x46ced0)); *t -= 1;
        shake_y = FUN_00402ac4(0x10) - 8;
        if (*t < 1) Vb(SL(0x46d314)) = 0;
        for (int i = 0; i < NSLOT; i++) { int32_t *o = O[i]; if ((o[2] & 0xff) == 1 && o[4] != -1) Vi(SPRP(o[4]) + 0x30) -= shake_y; }
    }
}

/* ---- drawing ---- */
static void draw_layer(int l)
{
    Layer *y = &LAY[l]; if (!y->t || !SURF[y->surf]) return;
    Image *im = SURF[y->surf];
    int cx = (LI[l][0] >> 5) - 0x800, cy = (LI[l][1] >> 5) - 0x800 + shake_y;
    int tw = y->tw, th = y->th;
    int fx = ((cx % tw) + tw) % tw, fy = ((cy % th) + th) % th;
    int tx0 = floor_div(cx, tw), ty0 = floor_div(cy, th);
    for (int ty = 0; ty * th - fy < 240; ty++) for (int tx = 0; tx * tw - fx < 320; tx++) {
        int mx = (((tx0 + tx) % y->w) + y->w) % y->w, my = (((ty0 + ty) % y->h) + y->h) % y->h;
        uint16_t id = y->t[my * y->w + mx];
        if (id == 0xffff) continue;
        int sx = (id % y->sheetcols) * tw, sy = (id / y->sheetcols) * th;
        if (l == 0 && id < 1024 && ov_on[id]) { sx = ov_x[id]; sy = ov_y[id]; }
        gfx_blit(im, sx, sy, tw, th, tx * tw - fx, ty * th - fy, 1);
    }
}
static void draw_sprites(int z)
{
    for (int i = 255; i >= 0; i--) {
        int32_t s = SPRP(i);
        if (Vi(s + 0x34) != z || !Vb(s + 0x3d)) continue;
        int img = Vi(s + 0x1c) + Vi(s + 0x20);
        { static int au = -1; if (au < 0) au = getenv("AKUJI_AUDIT") != NULL;
          if (au) { static unsigned char seen[4096]; int bad = img < 0 || img >= ncell || !SURF[CELL[img].surf] || CELL[img].w <= 0 || CELL[img].h <= 0;
              if (bad && img >= 0 && img < 4096 && !seen[img]) { seen[img] = 1; fprintf(stderr, "audit: sprite slot %d draws unusable image %d (ncell %d) z %d\n", i, img, ncell, z); }
              else if (bad && (img < 0 || img >= 4096)) fprintf(stderr, "audit: sprite slot %d image %d out of range\n", i, img); } }
        if (img < 0 || img >= ncell) continue;
        Cell *c = &CELL[img]; if (!SURF[c->surf]) continue;
        gfx_blit(SURF[c->surf], c->x, c->y, c->w, c->h, Vi(s + 0x2c), Vi(s + 0x30), 1);
    }
}
/* iris fade: four black bars closing on / opening from the screen edge (original FUN_0044dc70) */
int32_t FUN_0044dc48(int32_t o, int32_t a, int32_t dir)
{
    Vi(o + 8) = 0; Vi(o + 4) = a; Vb(o + 0xc) = (uint8_t)dir; Vb(o + 0xd) = 1;
    if (Vi(o + 4) == 0 && Vb(o + 0xc) == 0) Vi(o + 8) = 0x78;
    return 0;
}
void msgbox_step_draw(void); void item_step_draw(void);
void fade_draw_now(void)
{
    int32_t o = Vi(SL(0x46cb6c));
    if (!Vb(o + 0xd) || Vi(o + 4) != 0) return;
    int w = Vi(o + 8);
    if (w > 0) {
        gfx_fillrect(0, 0, w, 240, 0); gfx_fillrect(320 - w, 0, w, 240, 0);
        gfx_fillrect(0, 0, 320, w, 0); gfx_fillrect(0, 240 - w, 320, w, 0);
    }
    if (Vb(o + 0xc) == 1) { Vi(o + 8) += Vi(o + 0x10); if (Vi(o + 8) > 0x78) Vb(o + 0xd) = 0; }
    else { Vi(o + 8) -= Vi(o + 0x10); if (Vi(o + 8) < 0) Vb(o + 0xd) = 0; }
}
void frame_draw(void)
{
    int32_t *st = STG[G_stage];
    gfx_clear(0);
    for (int l = 2; l >= 0; l--) if (st[2 + l] != -1 && st[0xb + l] == 0) draw_layer(l);
    for (int z = 1; z <= 7; z++) draw_sprites(z);
    for (int l = 2; l >= 0; l--) if (st[2 + l] != -1 && st[0xb + l] == 1) draw_layer(l);
    if (G_mode == 0x3c || G_mode == 100 || G_mode == 0x8c || G_mode == 0x78) hud_draw();
    if (Vi(SL(0x46cf28)) != 0) msgbox_step_draw();
    if (Vi(SL(0x46cd00)) != 0) item_step_draw();
    draw_sprites(8);
    {   /* debug: AKUJI_HITBOX=1 outlines every object's collision box (player white, solid objects yellow, others red) */
        static int hb = -1; if (hb < 0) hb = getenv("AKUJI_HITBOX") != NULL;
        if (hb) for (int i = 0; i < NSLOT; i++) { int32_t *o = O[i]; if ((o[2] & 0xff) != 1) continue;
            int x0 = o[0x1e] / 32 - 0x800 - o[0x98 / 4] / 2 + o[0xa8 / 4], y0 = o[0x1f] / 32 - 0x800 - o[0x9c / 4] / 2 + o[0xac / 4];
            int w = o[0x98 / 4] - 2 * o[0xa8 / 4], h = o[0x9c / 4] - 2 * o[0xac / 4];
            uint16_t c = i == 0 ? 0xffff : o[0xf8 / 4] ? 0xffe0 : 0xf800;
            gfx_fillrect(x0, y0, w, 1, c); gfx_fillrect(x0, y0 + h - 1, w, 1, c); gfx_fillrect(x0, y0, 1, h, c); gfx_fillrect(x0 + w - 1, y0, 1, h, c); }
    }
}

/* ---- helpers the generated code expects (hand-written) ---- */
int32_t FUN_00457f98(int32_t a, int32_t b, int32_t sa, int32_t sb)      /* object overlap with the second box scaled */
{
    int32_t r[4], q[4];
    int32_t *oa = (int32_t *)VMP(a), *ob = (int32_t *)VMP(b);
    #define F_(o, off) (*(int32_t *)((uint8_t *)(o) + (off)))
    r[0] = ((F_(oa, 0x78) / 32) - F_(oa, 0x98) / 2) + F_(oa, 0xa8);
    r[1] = ((F_(oa, 0x7c) / 32) - F_(oa, 0x9c) / 2) + F_(oa, 0xac);
    r[2] = r[0] + F_(oa, 0x98) + F_(oa, 0xa8) * -2;
    r[3] = r[1] + F_(oa, 0x9c) + F_(oa, 0xac) * -2;
    q[0] = ((F_(ob, 0x78) / 32) - (F_(ob, 0x98) * sa) / 2) + F_(ob, 0xa8);
    q[1] = ((F_(ob, 0x7c) / 32) - (F_(ob, 0x9c) * sb) / 2) + F_(ob, 0xac);
    q[2] = q[0] + F_(ob, 0x98) * sa + F_(ob, 0xa8) * -2;
    q[3] = q[1] + F_(ob, 0x9c) * sb + F_(ob, 0xac) * -2;
    #undef F_
    memcpy(VMP(0x5fd000), r, 16); memcpy(VMP(0x5fd010), q, 16);
    return FUN_00451354(0x5fd000, 0x5fd010, 0, 0);
}
int32_t FUN_00450cbc(int32_t mus, int32_t arg) { (void)mus; (void)arg; extern void music_stop(void); music_stop(); return 0; }
int32_t FUN_00403a2c(int32_t p) { (void)p; return 0; }

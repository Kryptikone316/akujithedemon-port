/* Akuji port: player update (FUN_004585a8) and the collision / camera helpers it uses.
 * Object fields are addressed by byte offset like in the original (I(o,0x78) = x position). */
#include "game.h"

#define I(o, off) (*(int32_t *)((uint8_t *)(o) + (off)))
uint8_t INP[0x40];                       /* input state block (original 0x46cc58) */
#define IN32(off) (*(int32_t *)(INP + (off)))
int plat_x, plat_y, plat_on;             /* 0x484fac, 0x484fb0, 0x484fb4: result of the object-vs-object sweeps */

static int T(int a, int b) { (void)a; return b; }
static int half(int v) { return v / 2; }
static int sgn(int a, int b) { return b < a ? -1 : (a < b ? 1 : 0); }          /* FUN_0045114c(a,b) */
static uint8_t *tbl32(uint32_t slot) { return tbl(slot); }
#define TBL_I32(slot, idx) (((int32_t *)tbl32(slot))[idx])

static int tile_at(int l, int tx, int ty)
{
    Layer *y = &LAY[l]; if (!y->t) return 0;
    if (tx < 0 || ty < 0 || tx >= y->w || ty >= y->h) return 0;
    return y->t[ty * y->w + tx];
}

/* ---- object overlap: FUN_00451354 ---- */
static int rect_hit(const int *a, const int *b, int mx, int my)
{
    return (a[0] - b[0] < (b[2] - b[0]) - mx) && (b[0] - a[0] < (a[2] - a[0]) - mx) &&
           (a[1] - b[1] < (b[3] - b[1]) - my) && (b[1] - a[1] < (a[3] - a[1]) - my);
}
static void obj_rect(int32_t *o, int dx, int dy, int *r)
{
    r[0] = ((I(o, 0x78) + dx) / 32 - half(I(o, 0x98))) + I(o, 0xa8);
    r[1] = ((I(o, 0x7c) + dy) / 32 - half(I(o, 0x9c))) + I(o, 0xac);
    r[2] = I(o, 0x98) + r[0] + I(o, 0xa8) * -2;
    r[3] = I(o, 0x9c) + r[1] + I(o, 0xac) * -2;
}

/* FUN_00456b4c: horizontal sweep against solid objects; param_3 = dx, onlyPlayerSlots = param_5==1 */
int obj_sweep_x(int idx, int dx, int p4, int p5)
{
    int32_t *o = O[idx]; int hit = 0;
    if (!(o[2] & 0xff) || dx == 0) return 0;
    int r[4]; obj_rect(o, dx, 0, r);
    int lo = p5 == 1 ? 0 : 0x21, hi = p5 == 1 ? 0 : 0xff;
    for (int s = lo; s <= hi; s++) {
        int32_t *q = O[s];
        if (idx == s || !(q[2] & 0xff) || I(q, 0xf8) == 0) continue;
        if (I(o, 0x20) == 7 && I(q, 0xd4) == 0x5c) continue;
        if (I(q, 0xf8) == 1 && p4 == 1) continue;
        int b[4]; obj_rect(q, 0, 0, b);
        if (rect_hit(r, b, 0, 0)) {
            if (r[0] < b[0]) plat_x = -(abs(r[2] - b[0]) * 0x20); else plat_x = abs(r[0] - b[2]) * 0x20;
            hit = 1; break;
        }
    }
    return hit;
}
/* FUN_00456e0c: vertical sweep; sets the standing-on-object flag and push values */
int obj_sweep_y(int idx, int dy, int p4, int p5)
{
    int32_t *o = O[idx]; int hit = 0; plat_on = 0;
    if (!(o[2] & 0xff)) return 0;
    int r[4]; obj_rect(o, 0, dy, r);
    int lo = p5 == 1 ? 0 : 0x21, hi = p5 == 1 ? 0 : 0xff;
    for (int s = lo; s <= hi; s++) {
        int32_t *q = O[s];
        if (idx == s || !(q[2] & 0xff) || I(q, 0xf8) == 0) continue;
        if (I(o, 0x20) == 7 && I(q, 0xd4) == 0x5c) continue;
        if (I(q, 0xf8) == 2 && p4 == 1) continue;
        int b[4]; obj_rect(q, 0, 0, b);
        if (rect_hit(r, b, 0, 0)) {
            if (r[1] < b[1]) {
                if (abs(r[3] - b[1]) < 8) { plat_on = 1; I(q, 0x28) = 1; }
                plat_x = (((LI[0][2] + I(q, 0x78)) / 32 - half(I(q, 0x98))) - (I(o, 0x78) / 32 - half(I(o, 0x98)))) * 0x20;
                plat_y = abs(r[3] - b[1]) * -0x20;
                hit = 1;
            } else { plat_y = abs(r[1] - b[3]) * 0x20; hit = 1; }
            break;
        }
    }
    return hit;
}

/* ---- tile sweeps: FUN_00457300 (x) and FUN_004574dc (y); return first solid tile id or -1 ---- */
static int sweep_x(int32_t *o, int l, int mv, int dy, int camflag)
{
    if (!mv) return -1;
    int ed = sgn(0, mv) < 0 ? (I(o, 0xa0) - half(I(o, 0x98))) + I(o, 0xfc) : (half(I(o, 0x98)) - I(o, 0xa0)) + I(o, 0xfc) - 1;
    int cam = 0, ob = mv;
    if (camflag) { cam = mv; ob = 0; }
    int y0 = ((LI[l][1] / 32) + ((I(o, 0x7c) + dy) / 32) - half(I(o, 0x9c)) + I(o, 0xa4) + I(o, 0x100)) / LI[l][5];
    int y1 = ((LI[l][1] / 32) + ((I(o, 0x7c) + dy) / 32) + half(I(o, 0x9c)) - I(o, 0xa4) + I(o, 0x100) - 1) / LI[l][5];
    int cx = (LI[l][0] + cam) / 32, ox = (I(o, 0x78) + ob) / 32;
    for (int r = y0; r <= y1; r++) {
        int tx = (cx + ox + ed) / LI[l][4] - 0x80, ty = r - 0x80;
        int t = tile_at(l, tx, ty);
        if (t >= G_solid) return t;
    }
    return -1;
}
static int sweep_y(int32_t *o, int l, int mv, int dx, int camflag)
{
    if (!mv) return -1;
    int ed = sgn(0, mv) < 0 ? (I(o, 0xa4) - half(I(o, 0x9c))) + I(o, 0x100) : (half(I(o, 0x9c)) - I(o, 0xa4)) + I(o, 0x100) - 1;
    int cam = 0, ob = mv;
    if (camflag) { cam = mv; ob = 0; }
    int x0 = ((LI[l][0] / 32) + ((I(o, 0x78) + dx) / 32) - half(I(o, 0x98)) + I(o, 0xa0) + I(o, 0xfc)) / LI[l][4];
    int x1 = ((LI[l][0] / 32) + ((I(o, 0x78) + dx) / 32) + half(I(o, 0x98)) - I(o, 0xa0) + I(o, 0xfc) - 1) / LI[l][4];
    int cy = (LI[l][1] + cam) / 32, oy = (I(o, 0x7c) + ob) / 32;
    for (int c = x0; c <= x1; c++) {
        int ty = (cy + oy + ed) / LI[l][5] - 0x80, tx = c - 0x80;
        int t = tile_at(l, tx, ty);
        if (t >= G_solid) return t;
    }
    return -1;
}
/* FUN_00457150 / FUN_00457228: distance to the tile edge in 1/32 px */
static int snap_x(int32_t *o, int dir)
{
    int tw = LI[0][4], cm = (LI[0][0] / 32) % tw, r = dir;
    if (dir < 0) { int v = cm + (I(o, 0x78) / 32 - half(I(o, 0x98))) + I(o, 0xa0) + I(o, 0xfc); r = ((v / tw) * tw - v) * 0x20; }
    if (dir > 0) { int v = cm + ((I(o, 0x78) / 32 + half(I(o, 0x98))) - I(o, 0xa0)) + I(o, 0xfc) - 1; r = (((v / tw + 1) * tw - 1) - v) * 0x20; }
    return r;
}
static int snap_y(int32_t *o, int dir)
{
    int th = LI[0][5], cm = (LI[0][1] / 32) % th, r = dir;
    if (dir < 0) { int v = cm + (I(o, 0x7c) / 32 - half(I(o, 0x9c))) + I(o, 0xa4) + I(o, 0x100); r = ((v / th) * th - v) * 0x20; }
    if (dir > 0) { int v = cm + ((I(o, 0x7c) / 32 + half(I(o, 0x9c))) - I(o, 0xa4)) + I(o, 0x100) - 1; r = (((v / th + 1) * th - 1) - v) * 0x20; }
    return r;
}

/* ---- camera decisions: FUN_00459c1c / FUN_00459cd8 ---- */
static int cam_x_scroll(int32_t *o)
{
    int px = (I(o, 0x78) - 0x10000) / 32, dx = I(o, 0x80);
    if (px > 0x8f || dx >= 0) { if (px < 0xb1) return 0; if (dx < 1) return 0; }
    if (dx < 0) { if ((LI[0][0] + dx - 0x10000) / 32 < 0) return 0; }
    if (dx > 0) { if ((LI[0][6] - 10) * LI[0][4] < (LI[0][0] + dx - 0x10000) / 32) return 0; }
    return 1;
}
static int cam_y_scroll(int32_t *o)
{
    int py = (I(o, 0x7c) - 0x10000) / 32, dy = I(o, 0x84);
    if (py > 0x67 || dy >= 0) { if (py < 0x89) return 0; if (dy < 1) return 0; }
    if (dy < 0) { if ((LI[0][1] + dy - 0x10000) / 32 < 0) return 0; }
    if (dy > 0) { if ((float)LI[0][5] * ((float)LI[0][7] - 7.5f) < (float)((LI[0][1] + dy - 0x10000) / 32)) return 0; }
    return 1;
}
static void cam_move_x(int32_t *o, int scroll, int collided)
{
    I(o, 0x78) += I(o, 0x80);
    if (scroll) {
        int old = LI[0][0];
        I(o, 0x78) -= I(o, 0x80); LI[0][0] += I(o, 0x80);
        LI[0][2] = ((old / 32) - (LI[0][0] / 32)) * 0x20;
    }
    if (collided) I(o, 0x80) = 0;
}
static void cam_move_y(int32_t *o, int scroll, int collided)
{
    I(o, 0x7c) += I(o, 0x84);
    if (scroll) {
        int old = LI[0][1];
        I(o, 0x7c) -= I(o, 0x84); LI[0][1] += I(o, 0x84);
        LI[0][3] = ((old / 32) - (LI[0][1] / 32)) * 0x20;
    }
    if (collided) I(o, 0x84) = 0;
    /* FUN_004576b4: touching the deadly tile kills */
    int l = 0;
    int c0 = ((LI[l][1] / 32 + I(o, 0x7c) / 32 - half(I(o, 0x9c)) + I(o, 0xa4) + I(o, 0x100)) / LI[l][5]);
    int c1 = ((LI[l][1] / 32 + I(o, 0x7c) / 32 + half(I(o, 0x9c)) - I(o, 0xa4) + I(o, 0x100) - 1) / LI[l][5]);
    int r0 = ((LI[l][0] / 32 + I(o, 0x78) / 32 - half(I(o, 0x98)) + I(o, 0xa0) + I(o, 0xfc)) / LI[l][4]);
    int r1 = ((LI[l][0] / 32 + I(o, 0x78) / 32 + half(I(o, 0x98)) - I(o, 0xa0) + I(o, 0xfc) - 1) / LI[l][4]);
    for (int cy = c0; cy <= c1; cy++) for (int cx = r0; cx <= r1; cx++)
        if (tile_at(l, cx - 0x80, cy - 0x80) == G_deadtile) { I(o, 0x20) = 10; I(o, 0x48) = 0; return; }
}

/* special states handled in separate functions (not yet ported): cloud 6, bat 7, hurt 8 */
static void player_special(int32_t *o, int st) { (void)st; I(o, 0x20) = 0; }

void player_update(int32_t *o)
{
    uint8_t *in = INP;
    int32_t *P = O[0]; (void)P;
    SV32(0x11c0)++;
    if (SV32(0x11c0) > 0x3b) { SV32(0x11c0) = 0; SV32(0x11bc)++; }
    if (G_mode != 0x3c) return;
    int local14 = 0;
    SV32(0x11d8) = I(o, 0x88);
    int st = I(o, 0x20);
    const int32_t *anim_a = (const int32_t *)tbl(0x46d284), *anim_b = (const int32_t *)tbl(0x46d2d8);
    const int32_t *dirx = (const int32_t *)tbl(0x46cee4), *diry = (const int32_t *)tbl(0x46ce34);
    const int32_t *wpn = (const int32_t *)tbl(0x46cd44), *dieimg = (const int32_t *)tbl(0x46d0dc);
    (void)dirx; (void)diry; (void)wpn;
    int uVar6;
    switch (st) {
    case 0:
        if (in[0x10] == 0 && IN32(0) != 0) {
            if (IN32(0x18) == 0 || (IN32(0) != IN32(8) || SAVE[4] != 1)) { IN32(8) = IN32(0); IN32(0x18) = 0x1e; }
            else { sound_play(0x15); I(o, 0x20) = 1; }
        }
        I(o, 0x80) = IN32(0) << 5;
        break;
    case 1:
        I(o, 0x80) = IN32(0) * 0x40;
        if (IN32(0) != 0 || (IN32(0) == 0 && I(o, 0x5c) == 0)) I(o, 0x5c) = 8;
        if (I(o, 0x5c) != 0) I(o, 0x5c)--;
        if (I(o, 0x5c) == 1) { I(o, 0x20) = 0; I(o, 0x5c) = 0; I(o, 0x80) = 0; }
        break;
    case 2:
        I(o, 0x80) = I(o, 0x4c);
        break;
    case 9:
        I(o, 0x14) = dieimg[(I(o, 0x88) / 32)];
        I(o, 0x48)++;
        if (I(o, 0x48) < 0x79) return;
        G_mode = 100; return;
    case 10:
        if (I(o, 0x48) == 0) sound_play(0xc);
        I(o, 0x78) = 0; I(o, 0x7c) = 0;
        I(o, 0x48)++;
        if (I(o, 0x48) < 0x79) return;
        G_mode = 100; return;
    }
    if (I(o, 0x20) == 6 || I(o, 0x20) == 7 || I(o, 0x20) == 8) { player_special(o, I(o, 0x20)); return; }
    (void)anim_a; (void)anim_b; (void)local14; (void)uVar6; (void)T;
    /* movement and collision: the walk/jump/fire part is filled in by player_move() */
    extern void player_move(int32_t *o);
    player_move(o);
}

/* the second half of FUN_004585a8 */
void player_move(int32_t *o)
{
    uint8_t *in = INP;
    const int32_t *anim_a = (const int32_t *)tbl(0x46d284), *anim_b = (const int32_t *)tbl(0x46d2d8);
    int local14 = 0, uVar6;
    if ((uint32_t)I(o, 0x20) < 2) I(o, 0x38) -= I(o, 0x80);
    uVar6 = I(o, 0x80);
    if (I(o, 0xb0)) { I(o, 0x80) = I(o, 0xb0); I(o, 0xb0) = 0; }
    if (I(o, 0xb4)) { I(o, 0x84) = I(o, 0xb4); I(o, 0xb4) = 0; }
    if (I(o, 0x34) == 1) {
        if (IN32(0) < 0) I(o, 0x88) = 0x20;
        if (0 < IN32(0)) I(o, 0x88) = 0;
    } else {
        if (I(o, 0x80) < 0) I(o, 0x88) = 0x20;
        if (0 < I(o, 0x80)) I(o, 0x88) = 0;
    }
    int dir = I(o, 0x88) / 32;
    if ((uint32_t)I(o, 0x20) < 2) {
        if ((I(o, 0x80) == 0 || I(o, 0x34) != 0) && (IN32(0) == 0 || I(o, 0x34) != 1)) I(o, 0x1c) = 0;
        else {
            I(o, 0x48)++;
            if (I(o, 0x20) * -4 + 10 < I(o, 0x48)) { I(o, 0x48) = 1; I(o, 0x1c)++; if (2 < I(o, 0x1c)) I(o, 0x1c) = 1; }
        }
        I(o, 0x14) = anim_a[(I(o, 0x20) * 2 + I(o, 0x1c)) + dir * 5];
    }
    if (I(o, 0x20) == 2) {
        if (I(o, 0x84) < 0) I(o, 0x14) = anim_b[dir * 5];
        if (-1 < I(o, 0x84)) I(o, 0x14) = anim_b[dir * 5 + 1];
    }
    if (I(o, 0x20) == 3) {
        I(o, 0x14) = anim_b[dir * 5 + 2];
        I(o, 0x48)--;
        if (I(o, 0x48) < 1) { I(o, 0x48) = 0; I(o, 0x20) = I(o, 0x30); if (1 < (uint32_t)I(o, 0x30)) I(o, 0x20) = 0; I(o, 0x1c) = 0; }
    }
    if (I(o, 0x20) == 4) {
        I(o, 0x14) = anim_b[dir * 5 + 3];
        I(o, 0x48)++;
        if (4 < I(o, 0x48)) { I(o, 0x48) = 0; I(o, 0x20) = 2; I(o, 0x4c) = -I(o, 0x4c); sound_play(3); I(o, 0x84) = -0x90; }
    }
    if (I(o, 0x20) == 5) {
        if (I(o, 0x48) < 10) I(o, 0x14) = anim_b[dir * 5 + 4]; else I(o, 0x14) = anim_a[dir * 5];
        I(o, 0x48)++;
        if (0xf < I(o, 0x48)) { I(o, 0x48) = 0; I(o, 0x20) = 0; }
    }
    int sx = cam_x_scroll(o);
    if (obj_sweep_x(0, I(o, 0x80), 1, 0)) I(o, 0x80) = 0;
    int t = sweep_x(o, 0, I(o, 0x80), 0, sx);
    if (G_solid <= t) {
        I(o, 0x80) = snap_x(o, I(o, 0x80));
        local14 = 1;
        if (in[0x1c] == 1 && in[0x20] == 0 && I(o, 0x84) != 0 && SAVE[5] == 1) { I(o, 0x20) = 4; I(o, 0x48) = 0; I(o, 0x60) = 1; }
    }
    cam_move_x(o, sx, local14);
    if (in[0x1c] == 0 && I(o, 0x84) < 0 && I(o, 0x40) == 0) I(o, 0x84) = 0;
    int sy = cam_y_scroll(o);
    obj_sweep_y(0, I(o, 0x58) + 0x20, 1, 0);
    if (I(o, 0x58) != 0) I(o, 0x58) = 0;
    t = sweep_y(o, 0, 0x20, 0, sy);
    if (t < G_solid && plat_on == 0) {
        I(o, 0xb0) = 0; I(o, 0xb4) = 0;
        if (I(o, 0x84) < 1) I(o, 0x2c) = 0; else I(o, 0x2c)++;
        if (0x5a < I(o, 0x2c)) I(o, 0x2c) = 0x5a;
        if (I(o, 0x34) == 1) I(o, 0x80) = uVar6;
        I(o, 0x28) = 0; I(o, 0x34) = 0;
        if (I(o, 0x24) == 0) {
            I(o, 0x30) = I(o, 0x20);
            I(o, 0x4c) = I(o, 0x84) < 0 ? uVar6 : 0;
            I(o, 0x24) = 1;
        }
        if (1 < I(o, 0x20) - 4) I(o, 0x20) = 2;
        I(o, 0x84) += 4;
        if (0x200 < I(o, 0x84)) I(o, 0x84) = 0x200;
    } else {
        I(o, 0x24) = 0; I(o, 0x40) = 0; I(o, 0x60) = 0;
        if (I(o, 0x28) == 0) {
            I(o, 0x28) = 1;
            if (I(o, 0x2c) / 3 >= 0xb) sound_play(4); else if (0) sound_play(8);
            I(o, 0x20) = 3;
            I(o, 0x48) = I(o, 0x2c) / 3;
            if (I(o, 0x3c)) { I(o, 0x48) = I(o, 0x3c); I(o, 0x3c) = 0; }
            I(o, 0x80) = 0; I(o, 0x84) = 0;
        }
        if (plat_on == 1 && I(o, 0x34) == 0 && -1 < I(o, 0x84) && plat_y < 0) { I(o, 0x34) = 1; I(o, 0x38) = plat_x; }
        if (plat_on == 1 && I(o, 0x34) == 1) { I(o, 0xb0) = plat_x - I(o, 0x38); I(o, 0x84) = plat_y + 0x40; }
        if (in[0x1c] == 1 && in[0x20] == 0 && (uint32_t)I(o, 0x20) < 2) {
            I(o, 0x58) = -0x100; I(o, 0x60) = 1; I(o, 0x84) = -SV32(0x11d0);
            sound_play(3);
        }
    }
    t = sweep_y(o, 0, I(o, 0x84), 0, sy);
    if (G_solid <= t) { I(o, 0x84) = snap_y(o, I(o, 0x84)); local14 |= 2; }
    cam_move_y(o, sy, (local14 & 2) != 0);
    /* firing and charge (weapon objects are created by the shot module) */
    (void)T;
}

/* Akuji port: device diagnostics written to log.txt (stderr).
 *  - world position and stage on every input change (see akuji.c)
 *  - "wall:" lines when the player holds left or right on the ground, is not hurt or shooting, and does not move for three frames.
 *    The line names what stopped the player (a solid tile, a solid object, or NONE) so an invisible wall can be placed on the map. */
#include "game.h"
#include "platform.h"

static long pwx, pwy; static int stuck, nwall, lastwall = -1000;

long diag_wx(void) { return (LI[0][0] - 0x10000) + (O[0][0x1e] - 0x10000); }
long diag_wy(void) { return (LI[0][1] - 0x10000) + (O[0][0x1f] - 0x10000); }

void diag_frame(uint32_t keys, int frameno)
{
    if (G_mode != 0x3c || !(O[0][2] & 0xff)) { stuck = 0; return; }
    long wx = diag_wx(), wy = diag_wy();
    uint32_t lr = keys & (PK_LEFT | PK_RIGHT);
    int hold = lr == PK_LEFT ? -1 : lr == PK_RIGHT ? 1 : 0, st = O[0][8];
    if (hold && (st == 0 || st == 1) && wx == pwx && wy == pwy) stuck++; else stuck = 0;
    pwx = wx; pwy = wy;
    if (stuck != 3 || nwall >= 300 || frameno - lastwall < 20) return;
    nwall++; lastwall = frameno;
    int px = (int)(wx / 32), py = (int)(wy / 32), tw = LAY[0].tw, th = LAY[0].th, edge = px + hold * 12, why = 0, tid = -1, tx = edge / tw, tyy = 0;
    for (int ty = (py - 13) / th; ty <= (py + 12) / th; ty++)
        if (tx >= 0 && tx < LAY[0].w && ty >= 0 && ty < LAY[0].h && LAY[0].t[ty * LAY[0].w + tx] >= G_solid) { why |= 1; tid = LAY[0].t[ty * LAY[0].w + tx]; tyy = ty; }
    int oslot = -1, otype = 0;
    for (int k = 0x21; k < 256; k++) { int32_t *o = O[k]; if (!(o[2] & 0xff) || o[0xf8 / 4] == 0 || o[0xf8 / 4] == 1) continue;
        long ox = (LI[0][0] - 0x10000) + (o[0x1e] - 0x10000), oy = (LI[0][1] - 0x10000) + (o[0x1f] - 0x10000);
        if (labs(ox / 32 - px) < 32 && labs(oy / 32 - py) < 30) { why |= 2; oslot = k; otype = o[3]; } }
    fprintf(stderr, "wall: f=%d stage=%d pos=(%d,%d) tile=(%d,%d) dir=%d st=%d cause=%s", frameno, G_stage, px, py, px / tw, py / th, hold,
            st, why == 0 ? "NONE" : why == 1 ? "tile" : why == 2 ? "object" : "tile+object");
    if (why & 1) fprintf(stderr, " blocking tile (%d,%d) id %d", tx, tyy, tid);
    if (why & 2) fprintf(stderr, " object slot %d type %d", oslot, otype);
    if (!why) {                                    /* nothing explains it: list what is close */
        for (int k = 1; k < 256; k++) { int32_t *o = O[k]; if (!(o[2] & 0xff)) continue;
            long ox = (LI[0][0] - 0x10000) + (o[0x1e] - 0x10000), oy = (LI[0][1] - 0x10000) + (o[0x1f] - 0x10000);
            if (labs(ox / 32 - px) < 48 && labs(oy / 32 - py) < 48) fprintf(stderr, " [slot %d type %d solid %d at %d,%d]", k, o[3], o[0xf8 / 4], (int)(ox / 32), (int)(oy / 32)); }
    }
    fputc('\n', stderr);
}

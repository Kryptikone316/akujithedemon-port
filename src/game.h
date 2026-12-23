/* Akuji port: engine state shared between modules. Names follow the original program's data model:
 * object pool (0x121 slots x 65 ints), save block, stage table, event list, layer info. */
#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vm.h"
#include "gfx.h"

#define NOBJ 0x121
#define NSLOT 0x100                  /* the per-frame dispatcher walks slots 0..0xff */
extern int32_t O[NOBJ][65];          /* object pool; O[i][k] is the k-th int of slot i */
#define POS_BIAS 0x10000

/* save block: byte flags at [10+n], ints at the offsets the original uses */
extern uint8_t SAVE[0x11e4];
#define SV32(off) (*(int32_t *)(SAVE + (off)))
#define FLAG(n)   (SAVE[(n) + 10])

/* stage table (19 ints per stage) */
#define NSTAGE 100
extern int32_t STG[NSTAGE][19];
extern int nstage;

/* events (one per line of evNNN.dat) */
typedef struct { int kind, flagA, flagB, x, y; char spec[64]; char param[256]; uint8_t spawned, live; int obj; } Ev;
extern Ev *EV; extern int nev;

/* tile layers; LI = layer info ints (x, y, vx, vy, tw, th, w, h) */
typedef struct { int w, h, tw, th, sheetcols, sheetrows; uint16_t *t; int surf; } Layer;
extern Layer LAY[3];
extern int32_t LI[3][8];

/* image list: one cell per sprite image id */
typedef struct { int surf, x, y, w, h; } Cell;
extern Cell *CELL; extern int ncell;
extern Image *SURF[32];
extern char SURFNAME[32][64];

/* sprite store (DDDD sprites) */
typedef struct { int z, img, x, y; uint8_t vis; } Spr;
extern Spr SPR[256];

/* misc globals mirrored from the original */
extern int G_mode, G_solid, G_deadtile, G_stage, G_group;
extern int G_input[16];              /* see input.c */
extern char G_dir[512];

int  data_init(const char *gamedir);                /* open bmp.qda + exe tables */
void stage_enter(int n);                            /* FUN_00465a1c + 462210 */
void new_game(void);
int  spawn(int kind, int type, int x, int y);       /* FUN_004610c4 */
void ev_spawn(void);                                /* FUN_00454790 */
void frame_update(void);
void frame_draw(void);
uint8_t *tbl(uint32_t slot);                        /* resolve a table slot to a pointer in vm_mem */
void player_update(int32_t *o);
void sound_play(int id);
#endif

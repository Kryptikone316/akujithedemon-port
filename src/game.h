/* Akuji port: engine state. Everything the original keeps in its data segment lives in the VM mirror (vm.h) at the original
 * addresses, so that code translated from the original (gen/objs.c) and hand-written code see the same memory. */
#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vm.h"
#include "gfx.h"

#define NOBJ 0x121
#define NSLOT 0x100                                  /* the per-frame dispatcher walks slots 0..0xff */
#define POS_BIAS 0x10000
#define O      ((int32_t (*)[65])VMP(SL(0x46cb68)))  /* object pool, 0x121 slots of 65 ints */
#define SAVE   (VMP(SL(0x46cff0)))                   /* save block (0x11e4 bytes): byte flags at [10+n] */
#define SV32(off) (*(int32_t *)(SAVE + (off)))
#define FLAG(n)   (SAVE[(n) + 10])
#define LI     ((int32_t (*)[8])VMP(SL(0x46d144)))   /* layer info: x, y, vx, vy, tw, th, w, h (ints) */
#define INP    (VMP(SL(0x46cc58)))                   /* input state block */
#define IN32(off) (*(int32_t *)(INP + (off)))
#define STG    ((int32_t (*)[19])VMP(SL(0x46cfb4)))  /* stage table */
#define G_mode   Vi(SL(0x46d06c))
#define G_solid  Vi(SL(0x46cc44))
#define G_deadtile Vi(SL(0x46cf5c))
#define G_stage  Vi(SL(0x46d0e8))                    /* current stage number; the settings struct starts here */
#define G_phase  Vi(SL(0x46cc14))
#define G_sub    Vi(SL(0x46cef8))
#define G_sel    Vi(SL(0x46cf88))

/* events: 0x24-byte records at the array held by the variable at SL(0x46cce0) */
typedef struct { int32_t kind; uint8_t spawned, live, pad[2]; int32_t obj; uint32_t spec; int32_t x, y; uint32_t param; int32_t flagA, flagB; } Ev;
#define EVARR(i) ((Ev *)VMP(Vi(SL(0x46cce0)) + (i) * 0x24))
extern int nev;
#define EV_BASE 0x510004u

/* sprite store: DDDD sprites; struct at SPR_BASE + idx*0x80 (+0x14/0x15 stretch flags, +0x1c image, +0x20 frame offset,
 * +0x2c x, +0x30 y, +0x34 z (0 = free), +0x38 alpha, +0x3d visible) */
#define SPR_BASE 0x520000u
#define SPRP(i)  (SPR_BASE + (uint32_t)(i) * 0x80)

/* tile layers (native; the layer objects of the original are replaced by these) */
typedef struct { int w, h, tw, th, sheetcols, sheetrows; uint16_t *t; int surf; } Layer;
extern Layer LAY[3];
/* image list: one cell per sprite image id */
typedef struct { int surf, x, y, w, h; } Cell;
extern Cell *CELL; extern int ncell;
extern Image *SURF[32];
extern int nstage;
extern char G_dir[512];

int  data_init(const char *gamedir);
void stage_enter(int n);                            /* load stage n's data (FUN_00465a1c) */
void world_init(void);
void ev_spawn(void);                                /* FUN_00454790 */
void frame_update(void);
void frame_draw(void);
void reset_world(int keep);                         /* FUN_004653c8 */
void hud_draw(void); void hud_step(void);
void font_text(int x, int y, int style, const char *s);
/* hidden debug menu (debug.c) */
extern int G_dbg_unlocked, G_dbg_invuln, G_dbg_fly, G_dbg_fps, G_dbg_cpu, G_dbg_coords, G_dbg_cpu_pct, G_dbg_cpu_max; extern long G_dbg_fps10;
int dbg_banner_on(void);
void dbg_keys_frame(uint32_t keys); int dbg_title_step(void); void dbg_play_step(void); void dbg_menu(void); void dbg_overlay(void);
void dbg_fly_step(int32_t oa); void dbg_guard_pre(void); void dbg_guard_post(void); void dbg_reset_game(void); int data_stage_entry(int stage, int out[4]);
int32_t FUN_00458138(int32_t param_1);
void input_begin(uint32_t keys); void input_end(void);
int32_t SLOT_ADDR(uint32_t slot);
void diag_frame(uint32_t keys, int frameno);
long diag_wx(void);
long diag_wy(void);
#endif

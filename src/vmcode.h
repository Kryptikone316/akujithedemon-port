/* Akuji port: environment for the generated code (gen/*.c): VM accessors and the original program's helper functions */
#ifndef VMCODE_H
#define VMCODE_H
#include "game.h"
#define CONCAT44(h, l) ((int64_t)(((uint64_t)(uint32_t)(h) << 32) | (uint32_t)(l)))
#define CONCAT31(h, l) ((int32_t)(((uint32_t)(h) << 8) | ((l) & 0xff)))
#define CONCAT22(h, l) ((int32_t)(((uint32_t)(h) << 16) | ((l) & 0xffff)))
#define CONCAT11(h, l) ((int32_t)(((h) << 8) | ((l) & 0xff)))
typedef int32_t int3;
#define CONCAT12(h, l) ((int32_t)(((uint32_t)(h) << 16) | ((l) & 0xffff)))
#define CONCAT13(h, l) ((int32_t)(((uint32_t)(h) << 24) | ((l) & 0xffffff)))
#define LC(n) ((int32_t)(LCB + 0x100 - (n)))                                  /* locals whose address is taken: per-call frame in the VM stack */
extern uint32_t vm_sp;
#define GB(x, off, n) (((uint32_t)(x) >> (8 * (off))) & (((n) == 4) ? 0xffffffffu : ((1u << (8 * (n))) - 1)))
#define SB(x, off, n, v) ((x) = ((uint32_t)(x) & ~((((n) == 4) ? 0xffffffffu : ((1u << (8 * (n))) - 1)) << (8 * (off)))) | \
                           ((((uint32_t)(v)) & (((n) == 4) ? 0xffffffffu : ((1u << (8 * (n))) - 1))) << (8 * (off))))
int32_t FUN_004610c4(int32_t kind, int32_t type, int32_t x, int32_t y);
int32_t FUN_00450fd8(int32_t snd, int32_t id, int32_t flag);
int32_t FUN_00402ac4(int32_t n);
int32_t FUN_0044cfb8(int32_t store, int32_t idx);
int32_t FUN_0044cf1c(int32_t spr);
int32_t FUN_0044cf68(int32_t spr);
int32_t FUN_0044db5c(int32_t layer, int32_t x, int32_t y);
int32_t FUN_00451354(int32_t a, int32_t b, int32_t mx, int32_t my);
int32_t FUN_00454ef4(int32_t ev, int32_t mode);
int32_t FUN_00466e4c(void);
int32_t FUN_00403eb4(int32_t s, int32_t pos, int32_t len, int32_t out);
int32_t FUN_00407fa4(int32_t s);
int32_t FUN_00403d6c(int32_t a, int32_t b);
int32_t FUN_00402948(void);
int32_t FUN_00457f98(int32_t a, int32_t b, int32_t sa, int32_t sb);
int32_t FUN_00450cbc(int32_t mus, int32_t arg);
int32_t FUN_00403a2c(int32_t p);
int32_t FUN_0044dc48(int32_t o, int32_t a, int32_t dir);
int32_t FUN_00461400(int32_t obj, int32_t flag);
void pic_load(const char *name); void pic_free(void); void pic_draw(int x, int y, int key);
void pic_draw_rect(int dx, int dy, int sx, int sy, int w, int h);
void tile_set(int layer, int x, int y, int v);
void item_screen_start(void); void ending_begin(void); void ending_step(void);
void music_play_id(int id, int loop); int music_busy(void); void fade_draw_now(void);
#define VS(s) vm_tmp_str(s)
#define LCALL(self, off, a, b) vm_lcall((self), (off), (a), (b))
int32_t vm_lcall(uint32_t self, int off, int32_t a, int32_t b);
#define PICFILE(n) pic_load(vm_str(n))
#define PICQDA(n) pic_load(vm_str(n))
#endif

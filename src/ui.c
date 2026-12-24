/* Akuji port: picture slot, item screen (FUN_00456698 / FUN_004568d0), tile writes, ending (placeholder), music glue */
#include "vmcode.h"
#include "platform.h"
#include "font.h"
#include "lang.h"
#include <math.h>

void script_next(void); void fade_start(int dir); int fade_active(void);
int msg_box_y(void); void ui_box(int x0, int y0, int rows, int cols);
int input_pressed_ok(void);
void music_play_name(const char *name, int loop); int music_busy(void); void settings_save(void);
void play_music_idx(int idx, int loop);

/* ---- picture surface (the original's single reusable surface at SL(0x46d1f0): op/ed/omake/power bitmaps) ---- */
static Image *PIC;
void pic_load(const char *name) { PIC = qda_image(name); Vi(SL(0x46d1f0)) = PIC ? 0x534000 : 0; }
void pic_free(void) { PIC = NULL; Vi(SL(0x46d1f0)) = 0; }
void pic_draw(int x, int y, int key) { if (PIC) gfx_blit(PIC, 0, 0, PIC->w < 320 ? PIC->w : 320, PIC->h < 240 ? PIC->h : 240, x, y, key & 1); }
void pic_draw_rect(int dx, int dy, int sx, int sy, int w, int h) { if (PIC) gfx_blit(PIC, sx, sy, w, h, dx, dy, 1); }

void tile_set(int layer, int x, int y, int v)
{
    Layer *l = &LAY[layer];
    if (l->t && x >= 0 && y >= 0 && x < l->w && y < l->h) l->t[y * l->w + x] = (uint16_t)v;
}

/* ---- item screen ---- */
static char *saved_music;
void music_remember(void);
void music_restore(void);
void item_screen_start(void)
{
    pic_free(); pic_load("power.bmp");
    FUN_00450fd8(0, 0x10, 1);
    music_remember();
    play_music_idx(4, 0);
    int32_t evi = Vi(SL(0x46ce7c)); int32_t ob = EVARR(evi)->obj;
    int id = O[ob][6];
    uint32_t names = SL(0x46d1ec);
    char msg[200], nm[100];
    { const char *n0 = vm_str(Vu(names + id * 4)); snprintf(nm, sizeof nm, "%s", n0 ? n0 : ""); char *a = nm; while (*a == ' ') a++; memmove(nm, a, strlen(a) + 1);
      size_t l = strlen(nm); while (l && nm[l - 1] == ' ') nm[--l] = 0; }
    { const char *tpl = L("[%s] is discovered!"); char *pc = strstr(tpl, "%s");
      if (pc) { snprintf(msg, sizeof msg, "%.*s%s%s", (int)(pc - tpl), tpl, nm, pc + 2); } else snprintf(msg, sizeof msg, "[%s] is discovered!", nm); }
    Vu(SL(0x46cff4)) = vm_str_new(msg); Vu(SL(0x46cff8)) = 0; Vu(SL(0x46cffc)) = 0;
    Vi(SL(0x46cd00)) = 1; Vi(SL(0x46cda0)) = 1;
    if (id == 0 && SV32(0x11cc) == 0) SV32(0x11cc) = 1;
    if (id == 1 && SV32(0x11cc) != 3) SV32(0x11cc) = 2;
    if (id == 2) SV32(0x11cc) = 3;
    if (id == 3) SV32(0x11d0) = 0x84;
    if (id >= 4 && id <= 7) SAVE[id] = 1;
    FUN_00461400(SL(0x46cb68) + ob * 0x104, 0);
    (void)saved_music;
}

void item_step_draw(void)
{
    if (Vi(SL(0x46cda0)) == 1) {
        pic_draw(0, 0, 0);
        const char *m = vm_str(Vu(SL(0x46cff4)));
        if (m) { char mm[200]; snprintf(mm, sizeof mm, "%s", m); char *q = mm; while (*q == ' ') q++; ttf_text_fit((320 - ttf_width_fit(q, 308)) >> 1, 0xd8, q, rgb565(255, 255, 255), rgb565(0, 0, 255), 308); }
    }
    if (!music_busy()) {
        music_restore();
        Vi(SL(0x46cd00)) = 0;
        script_next();
        if (Vi(SL(0x46cda0)) == 1) pic_free();
        Vi(SL(0x46cda0)) = 0;
    }
}

/* ---- ending (FUN_00463624, mode 0x96): picture slides, credits scroll, "complete" reveal, results screen ---- */
void play_music_idx(int idx, int loop);
void music_play_name(const char *name, int loop);
void stage_enter(int n);

void ending_begin(void)
{
    stage_enter(0);
    G_phase = 0; G_sub = 0; G_mode = 0x96; Vi(SL(0x46d298)) = 0; Vi(SL(0x46d174)) = 0;
}

typedef struct { int y, h, w, sy, sx; } Scroll;
static Scroll SC[17] = {
    {0xf0, 0x10, 0xb0, 0, 0}, {0x130, 0x10, 0x50, 0, 0xb0}, {0x140, 0x10, 0x50, 0x10, 0xc0}, {0x160, 0x4b, 100, 0x40, 0},
    {0x1f0, 0x10, 0x40, 0, 0x100}, {0x200, 0x10, 0x50, 0x10, 0xc0}, {0x220, 0x4b, 100, 0x40, 100}, {0x2b0, 0x10, 0x40, 0x10, 0x30},
    {0x2c0, 0x10, 0x30, 0x10, 0x110}, {0x2e0, 0x4b, 100, 0x40, 200}, {0x370, 0x10, 0x50, 0x10, 0x70}, {0x380, 0x10, 0x40, 0x20, 0},
    {0x3a0, 0x4b, 100, 0x8b, 0}, {0x430, 0x10, 0x30, 0x10, 0}, {0x440, 0x10, 0x50, 0x10, 0xc0}, {0x460, 0x4b, 100, 0x8b, 100},
    {0x550, 0x10, 0x10, 0x30, 0} };
static Scroll scr[17]; static int scr_tick, scr_done;

static void scroll_step(void)                                           /* FUN_004515b4 */
{
    int move = 0;
    if (!scr_done && ++scr_tick > 2) { move = 1; scr_tick = 0; }
    for (int i = 0; i < 17; i++) {
        if (move) scr[i].y--;
        if (scr[i].y < -scr[i].h && i == 16) move = 1;
        if (-scr[i].h <= scr[i].y && scr[i].y < 0xf1) pic_draw_rect((320 - scr[i].w) >> 1, scr[i].y, scr[i].sx, scr[i].sy, scr[i].w, scr[i].h);
    }
    if (scr[16].y < 0x78 - (scr[16].h >> 1)) scr_done = 1;
}

void ending_step(void)
{
    #define IDX Vi(SL(0x46d298))
    #define TMR Vi(SL(0x46d174))
    uint16_t fillc = rgb565(0xff, 0xdf, 0xa3), outl = rgb565(0x7e, 0x5b, 0x35);
    uint32_t pn = SL(0x46d018), ti = SL(0x46d038), strs = SL(0x46cedc), dur = SL(0x46d260);
    uint32_t tab = SL(0x46d154);
    if (G_phase == 0) { G_phase = 1; IDX = 0; TMR = 0; music_stop(); }
    if (G_phase == 2) {
        if (IDX == 0) {
            IDX = 1; pic_free(); pic_load("ed005.bmp");
            memcpy(scr, SC, sizeof scr); scr_tick = 0; scr_done = 0;
            play_music_idx(14, 1);
        }
        scroll_step();
        if (scr_done) { pic_free(); G_phase = 3; IDX = 0; TMR = 0; pic_load("ed005.bmp"); }
    } else if (G_phase == 3) {
        static const int R[5] = {0, 0x5c, 0x7a, 0x93, 0xb3};
        if (IDX >= 1 && IDX <= 4) pic_draw_rect(0x66, 0x68, 0x40, 0x20, R[IDX] - 0x40, 0x20);
        if (++TMR > 0x3c) {
            TMR = 0;
            if (IDX < 4) {
                IDX++;
                if (IDX == 4) { FUN_00450fd8(0, 0xc, 1); G_phase = 4; IDX = 0; TMR = 0; }
                else FUN_00450fd8(0, 0xe, 1);
            }
        }
    } else if (G_phase == 4) {
        if (IDX == 0) {
            pic_draw_rect(0x66, 0x68, 0x40, 0x20, 0xb3 - 0x40, 0x20);
            if (++TMR > 600) { IDX = 1; TMR = 0; music_stop(); }
        }
        if (IDX == 1 && !music_busy()) { G_phase = 5; IDX = 0; TMR = 0; play_music_idx(6, 1); }
    } else if (G_phase == 5) {
        if (IDX == 0) { Vi(Vi(SL(0x46cb6c)) + 0x10) = 2; FUN_0044dc48(Vi(SL(0x46cb6c)), 0, 0); pic_free(); pic_load("Option.bmp"); IDX = 1; }
        pic_draw(0, 0, 1);
        if (++TMR > 0x3c) {
            TMR = 0;
            if (IDX < 6 && IDX != 999) { IDX++; FUN_00450fd8(0, IDX == 6 ? 0x2c : 1, 1); }
        }
        extern void font_text(int, int, int, const char *);
        char b[48];
        if (IDX > 1) { font_text(0x60, 0x30, 2, vm_str(0x4643c8)); font_text(0x60, 0xb8, 2, vm_str(0x4643e4)); }
        if (IDX > 2) {
            font_text(0x68, 0x50, 2, vm_str(0x464400));
            int t = SV32(0x11bc); snprintf(b, sizeof b, "%.2d:%.2d:%.2d", t / 0xe10, (t / 0x3c) % 0x3c, t % 0x3c);
            font_text(0x98, 0x50, 0, b);
        }
        int rate; { int c = SV32(0x11c4), q = c / 4, r = c % 4; rate = (r > 2 || (r == 2 && (q & 1))) ? q + 1 : q; if (c == 118) rate = 29; }   /* count / 400 * 100 rounded to even, no FPU; 118 is the one count up to 400 where the original (x87) lands just under 29.5 */
        if (IDX > 3) { font_text(0x68, 0x60, 2, vm_str(0x464430)); snprintf(b, sizeof b, "%03d%%", rate); font_text(0x98, 0x60, 0, b); }
        uint8_t *cfg = VMP(SL(0x46d0e8));
        if (IDX > 4) {
            extern Image *SURF[32];
            for (int i = 0; i < 7; i++) {
                if (SAVE[i + 0x4ac] == 0) { if (SURF[4]) gfx_blit(SURF[4], 0x120, 0xa0, 0x20, 0x20, i * 0x22 + 0x28, 0x78, 1); }
                else { if (SURF[4]) gfx_blit(SURF[4], (i + 2) * 0x20, 0xa0, 0x20, 0x20, i * 0x22 + 0x28, 0x78, 1); cfg[0x2c + i] = 1; }
            }
        }
        if (IDX > 5) {
            int rk = rate > 0x32; if (rate > 0x46) rk = 2;
            if (rate > 0x5a) { rk = 3; cfg[0x1c] = 1; }
            if (SV32(0x11bc) < 0x709) { rk = 4; cfg[0x1c] = 1; cfg[0x1d] = 1; }
            font_text(0x88, 0xa8, TMR % 3, vm_str(Vu(SL(0x46d2f0) + rk * 4)));
            if (input_pressed_ok() && IDX != 999) { IDX = 999; Vi(Vi(SL(0x46cb6c)) + 0x10) = 2; FUN_0044dc48(Vi(SL(0x46cb6c)), 0, 1); }
            if (IDX == 999 && !fade_active()) {
                music_stop(); FUN_0044dc48(Vi(SL(0x46cb6c)), 0, 0); pic_free(); settings_save();
                G_phase = 0; G_mode = 10; Vi(Vi(SL(0x46cb6c)) + 0x10) = 2; FUN_0044dc48(Vi(SL(0x46cb6c)), 0, 0);
            }
        }
    } else {                                                           /* phase 1: the picture slides */
        int draw = 1;
        if (TMR == 999) {
            if (!fade_active()) { pic_free(); music_stop(); G_phase = 2; IDX = 0; TMR = 0; draw = 0; }
        } else {
            if (IDX != 4 && IDX != 6) TMR--;
            if (TMR < 1 || (!music_busy() && (IDX == 4 || IDX == 6))) {
                IDX++; TMR = Vi(dur + IDX * 4 - 4) * 0x3c;
                if (IDX == 1) play_music_idx(10, 1);
                if (IDX == 3) music_stop();
                if (IDX == 4) play_music_idx(12, 0);
                if (IDX == 6) play_music_idx(13, 0);
                if (IDX > 6) { IDX = 6; TMR = 999; fade_start(1); }
                else {
                    pic_free();
                    int n = Vi(pn + IDX * 4 - 4);
                    if (n != -1) { char nm[32]; snprintf(nm, sizeof nm, "ed%.3d.bmp", n); pic_load(nm); }
                }
            }
        }
        if (draw) {
            if (Vi(pn + IDX * 4 - 4) != -1) pic_draw_rect(0x28, 8, 0, 0, 0xf0, 0xb4);
            int t = Vi(ti + IDX * 4 - 4);
            const char *a = vm_str(Vu(strs + t * 4)), *b2 = vm_str(Vu(strs + t * 4 + 4));
            if (a) ttf_text_fit(0x38, 200, a, fillc, outl, 250);
            if (b2) ttf_text_fit(0x38, 0xd8, b2, fillc, outl, 250);
        }
    }
}

/* Akuji port: picture slot, item screen (FUN_00456698 / FUN_004568d0), tile writes, ending (placeholder), music glue */
#include "vmcode.h"
#include "platform.h"
#include "font.h"

void script_next(void); void fade_start(int dir); int fade_active(void);
int msg_box_y(void); void ui_box(int x0, int y0, int rows, int cols);
int input_pressed_ok(void);
void music_play_name(const char *name, int loop); int music_busy(void);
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
    char msg[160]; snprintf(msg, sizeof msg, "%s%s%s", vm_str(0x4568b0), vm_str(Vu(names + id * 4)) ? vm_str(Vu(names + id * 4)) : "", vm_str(0x4568bc));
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
        if (m) ttf_text((320 - (int)strlen(m) * 6) >> 1, 0xd8, m, rgb565(255, 255, 255), rgb565(0, 0, 255));
    }
    if (!music_busy()) {
        music_restore();
        Vi(SL(0x46cd00)) = 0;
        script_next();
        if (Vi(SL(0x46cda0)) == 1) pic_free();
        Vi(SL(0x46cda0)) = 0;
    }
}

/* ---- ending (the full ending sequence is not done yet: a short fade back to the title) ---- */
void ending_begin(void) { Vi(SL(0x46cc14)) = 0; G_mode = 0x96; Vi(SL(0x46d298)) = 0; Vi(SL(0x46d174)) = 0; }
void ending_step(void)
{
    if (G_phase == 0) { G_phase = 1; fade_start(1); }
    if (G_phase == 1 && !fade_active()) { G_phase = 0; G_mode = 10; }
}

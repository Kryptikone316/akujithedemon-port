/* Akuji port: game flow = the mode machine of the original's timer callback (FUN_00464d2c).
 * modes: 10 title init, 0x14 title/options, 0x28 start/continue, 0x1e enter stage, 0x3c play, 0x82 pause, 0x8c event script,
 *        100 game over, 0x96 ending, 999 quit.  Menu code is written by hand from the decompile (it is drawing + a few variables). */
#include <time.h>
#include "vmcode.h"
#include "platform.h"
#include "font.h"
#include "lang.h"

void fade_start(int dir); int fade_active(void);
void script_step(void); void msgbox_step_draw(void); void item_step_draw(void);
void music_play_name(const char *name, int loop); int music_busy(void);
void enter_stage(void); void new_game(void); void anim_setup(int);
int input_pressed_ok(void);

#define FADE Vi(SL(0x46cb6c))
#define S(va) vm_str(va)

static void text(int x, int y, int style, const char *s, int center)           /* FUN_004511ec */
{
    if (!s) return;
    extern int font_text_width(const char *);
    if (center) x = (320 - font_text_width(s)) / 2;
    font_text(x, y, style, s);
}
static void fill_black(void) { gfx_clear(0); }
static void surf(int k, int x, int y, int key)                                  /* whole 320x240 stage-set picture */
{
    if (k >= 0 && k < 32 && SURF[k]) gfx_blit(SURF[k], 0, 0, SURF[k]->w < 320 ? SURF[k]->w : 320, SURF[k]->h < 240 ? SURF[k]->h : 240, x, y, key);
}

/* ---- music: names from the original's table at SL(0x46d154) ---- */
void play_music_idx(int idx, int loop)
{
    uint32_t tab = SL(0x46d154);
    const char *n = S(Vu(tab + idx * 4));
    if (n) music_play_name(n, loop);
}
void music_play_id(int id, int loop) { play_music_idx(id, loop); }
int32_t FUN_00450f14(int32_t obj, int32_t name, int32_t loop) { (void)obj; const char *n = S(name); if (n) music_play_name(n, loop); return 0; }
int32_t FUN_00450f74(int32_t obj, int32_t name, int32_t loop) { return FUN_00450f14(obj, name, loop); }
int32_t FUN_00450fd0(void) { return music_busy(); }

/* ---- shared ---- */
static int cur_mode_prev;

/* ---- screens that only change when the cursor or a setting moves ----
 * The pause menu, the title list and the options page are drawn on top of a full redraw of the stage behind them, which cost about as
 * much as a frame of play. ui_sig() describes everything such a screen shows; while it is unchanged the frame buffer is left alone
 * (it still holds the picture) and only the input handling runs. 0 means "draw normally": any other mode, a fade bar on the screen,
 * a message box, the debug readouts or the unlock banner. */
static int ui_still; static uint32_t ui_last_sig;
static int music_level;                                                          /* 0..10, set up with the options below */
extern int G_btn_jump, G_btn_fire;
static uint32_t ui_sig(void)
{
    uint8_t *cfg = VMP(SL(0x46d0e8));
    uint32_t h = 2166136261u;
    #define MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    if (G_dbg_fps || G_dbg_cpu) return 0;                                       /* the readouts change every second */
    if (G_mode == 0x82) {
        if (Vi(SL(0x46cf28)) != 0 || Vi(SL(0x46cd00)) != 0) return 0;           /* a message box or item screen still steps and draws */
        MIX(0x82); MIX(G_phase); MIX(G_sel); MIX(*(int32_t *)(cfg + 0x24)); MIX(music_level);
    } else if (G_mode == 0x14 && (G_sub == 0 || G_sub == 1)) {
        if (Vb(Vi(SL(0x46cb6c)) + 0xd)) return 0;                                /* an iris fade is running over the picture */
        if (dbg_banner_on()) return 0;
        MIX(0x14); MIX(G_sub); MIX(G_sel); MIX(lang_current());
        if (G_sub == 1) {
            MIX(*(int32_t *)(cfg + 4)); MIX(*(int32_t *)(cfg + 0x24)); MIX(music_level); MIX(G_btn_jump); MIX(G_btn_fire); MIX(*(int32_t *)(cfg + 0x28));
        }
    } else return 0;
    #undef MIX
    return h | 1;
}
static int ui_screen_still(void)
{
    uint32_t sig = ui_sig();
    int still = sig && sig == ui_last_sig;
    ui_last_sig = sig;                                                           /* 0 after any ordinary frame, so the next screen draws once */
    return still;
}


static void mode10(void)                                                         /* FUN_0046214c: back to the title */
{
    reset_world(0);
    G_stage = 0; stage_enter(0);
    anim_setup(0);
    play_music_idx(0, 0);
    G_phase = 0; G_sub = 0; G_mode = 0x14;
    G_sel = 0;
}

static void title_draw_menu(void)
{
    surf(1, 0, 0, 1);
    gfx_dim(231, 130, 82, 71, 200);                  /* a little darker behind the menu words */
    text(0xee, 0x88, 2, S(0x462d74), 0); text(0xee, 0x98, 2, S(0x462d88), 0); text(0xee, 0xa8, 2, S(0x462d9c), 0); text(0xee, 0xb8, 2, S(0x462db0), 0);
    text(0, 0xd8, 0, S(0x462dc4), 1);
    text(0xe6, (G_sel * 2 + 0x11) * 8, 1, S(0x462de4), 0);
}

/* options (sub-mode 1 of the title). The original lists 10 items; FULL SCREEN, WAIT and SOFTWARE VSYNC do nothing on the handheld and
 * the key assignment is the console's button layout, so those are left out here. The port adds MUSIC VOLUME (the original's MIDI
 * volume was the PC's), LANGUAGE, and JUMP / FIRE BUTTON (the original's key assignment, for the handheld's A B X Y L R):
 * 0 GAME LEVEL, 1 SE VOLUME, 2 MUSIC VOLUME, 3 LANGUAGE, 4 JUMP BUTTON, 5 FIRE BUTTON, 6 GALLERY, 7 EXIT. Kept in save/settings.txt. */
static const char *LEVELS[3] = {"EASY", "NORMAL", "HARD"};
static int music_level = 8;                                                       /* 0..10 */
/* button assignment (the original's JUMP / FIRE BUTTON ASSIGN): index into BTN_NAMES, read by the platform layer; START stays pause */
int G_btn_jump = 0, G_btn_fire = 1;
const char *const BTN_NAMES[BTN_N] = {"A", "B", "X", "Y", "L", "R"};
static void btn_change(int *me, int *other, int dx)
{
    int old = *me, v = (old + dx + BTN_N) % BTN_N;
    if (v == *other) *other = old;                                                 /* taking the other action's button swaps the two */
    *me = v;
}
void music_set_volume(int pct);

void settings_save(void)
{
    uint8_t *cfg = VMP(SL(0x46d0e8));
    FILE *f = fopen(fs_file_path("settings.txt", G_dir), "w"); if (!f) return;
    fprintf(f, "language %s\nlevel %d\nse_volume %d\nmusic_volume %d\njump_button %d\nfire_button %d\nunlocked", LANGS[lang_current()].code, *(int32_t *)(cfg + 4), *(int32_t *)(cfg + 0x24), music_level, G_btn_jump, G_btn_fire);
    for (int i = 0; i < 7; i++) fprintf(f, " %d", cfg[0x1c + i] ? 1 : 0);      /* what the ending unlocked: Normal/Hard ranks ... */
    fprintf(f, "\ngallery");
    for (int i = 0; i < 7; i++) fprintf(f, " %d", cfg[0x2c + i] ? 1 : 0);
    fprintf(f, "\n");
    fclose(f);
}
void settings_load(void)
{
    uint8_t *cfg = VMP(SL(0x46d0e8));
    *(int32_t *)(cfg + 0x24) = 10;                                                   /* the original's default (it was never loaded here) */
    FILE *f = fopen(fs_file_path("settings.txt", G_dir), "r");
    if (f) {
        char k[32]; int v;
        while (fscanf(f, "%31s", k) == 1) {
            if (!strcmp(k, "unlocked") || !strcmp(k, "gallery")) {
                int base = k[0] == 'u' ? 0x1c : 0x2c;
                for (int i = 0; i < 7; i++) { if (fscanf(f, "%d", &v) != 1) break; cfg[base + i] = v ? 1 : 0; }
                continue;
            }
            if (!strcmp(k, "language")) { char lc[16]; if (fscanf(f, "%15s", lc) == 1) lang_set_code(lc); continue; }
            if (fscanf(f, "%d", &v) != 1) break;
            if (!strcmp(k, "level") && v >= 0 && v <= 2) *(int32_t *)(cfg + 4) = v;
            else if (!strcmp(k, "se_volume") && v >= 0 && v <= 10) *(int32_t *)(cfg + 0x24) = v;
            else if (!strcmp(k, "music_volume") && v >= 0 && v <= 10) music_level = v;
            else if (!strcmp(k, "jump_button") && v >= 0 && v < BTN_N) G_btn_jump = v;
            else if (!strcmp(k, "fire_button") && v >= 0 && v < BTN_N) G_btn_fire = v;
        }
        fclose(f);
    }
    if (G_btn_jump == G_btn_fire) { G_btn_jump = 0; G_btn_fire = 1; }               /* a hand-edited file must not give both to one button */
    audio_set_volume(*(int32_t *)(cfg + 0x24) * 10);
    music_set_volume(music_level * 10);
}

static void options(void)
{
    uint8_t *cfg = VMP(SL(0x46d0e8));
    int32_t *level = (int32_t *)(cfg + 4), *vol = (int32_t *)(cfg + 0x24), *gal = (int32_t *)(cfg + 0x28);
    if (!ui_still) {
        surf(2, 0, 0, 1);
        gfx_dim(0, 0, 320, 240, 208);                   /* a little darker behind the menu words */
        text(0, 0x20, 2, S(0x462df8), 1);
        text(0x28, 0x38, 2, S(0x462e0c), 0);
        text(0x28, 0x48, 2, S(0x462eb0), 0);
        text(0x28, 0x58, 2, L("MUSIC VOLUME"), 0);
        text(0x28, 0x68, 2, L("LANGUAGE"), 0);
        text(0x28, 0x78, 2, L("JUMP BUTTON"), 0);
        text(0x28, 0x88, 2, L("FIRE BUTTON"), 0);
        text(0x28, 0x98, 1, S(0x462ec4), 0);
        text(0x28, 0xa8, 2, S(0x462ed4), 0);
        {   uint32_t nm = Vu(SL(0x46d1a0) + *level * 4); int st = Vi(SL(0x46d348) + *level * 4);
            text(0xe8, 0x38, st, S(nm) ? S(nm) : LEVELS[*level], 0); }
        char b[16]; snprintf(b, sizeof b, "%3d%%", *vol * 10);
        text(0xe8, 0x48, 0, b, 0);
        snprintf(b, sizeof b, "%3d%%", music_level * 10);
        text(0xe8, 0x58, 0, b, 0);
        { extern int hud_force_ttf; hud_force_ttf = 1; text(0xe8, 0x68, 0, lang_name(lang_current()), 0); hud_force_ttf = 0; }
        text(0xe8, 0x78, 0, BTN_NAMES[G_btn_jump], 0);
        text(0xe8, 0x88, 0, BTN_NAMES[G_btn_fire], 0);
        uint32_t gn = Vu(SL(0x46d010) + *gal * 4);
        text(0xe8, 0x98, 2, S(gn), 0);
        if (cfg[*gal + 0x2c] == 1) text(0x108, 0x98, 0, S(0x462f04), 0); else text(0x108, 0x98, 2, S(0x462f10), 0);
        text(0xe0, (G_sel * 2 + 7) * 8, 1, S(0x462f1c), 0);
    }
    int dx = IN32(0), dy = IN32(4);
    if (INP[0x10] == 0) {
        if (dy) sound_play(0);
        switch (G_sel) {
        case 0: if (dx && *level + dx >= 0 && *level + dx <= 2) { sound_play(1); *level += dx; settings_save(); } break;
        case 1: if (dx && *vol + dx >= 0 && *vol + dx <= 10) { sound_play(1); *vol += dx; audio_set_volume(*vol * 10); settings_save(); } break;
        case 2: if (dx && music_level + dx >= 0 && music_level + dx <= 10) { sound_play(1); music_level += dx; music_set_volume(music_level * 10); settings_save(); } break;
        case 3: if (dx) {
                int i = lang_current();
                do { i = (i + dx + NLANGS) % NLANGS; } while (!lang_available(i));
                sound_play(1); lang_set(i); settings_save();
            } break;
        case 4: if (dx) { sound_play(1); btn_change(&G_btn_jump, &G_btn_fire, dx); settings_save(); } break;
        case 5: if (dx) { sound_play(1); btn_change(&G_btn_fire, &G_btn_jump, dx); settings_save(); } break;
        case 6: if (dx && *gal + dx >= 0 && *gal + dx <= 6) { sound_play(0); *gal += dx; } break;
        }
        G_sel += dy; if (G_sel < 0) G_sel = 7; if (G_sel > 7) G_sel = 0;
    }
    if (input_pressed_ok()) {
        if (G_sel == 6) {
            if (cfg[*gal + 0x2c] == 1) {
                char nm[32]; snprintf(nm, sizeof nm, "omake%.02d.bmp", *gal + 1);
                pic_load(nm); sound_play(1); G_sub = 2;
            } else sound_play(2);
        }
        if (G_sel == 7) { sound_play(1); G_sub = 0; G_sel = 2; }
    }
}

static void title(void)                                                          /* FUN_00462330 */
{
    if (G_sub == 0) {
        if (!ui_still) title_draw_menu();
        int dbg_sw = dbg_title_step();                                           /* hidden code; swallow L1/R1 confirm presses that belong to it */
        if (INP[0x10] == 0) {
            int dy = IN32(4);
            G_sel += dy;
            if (dy) sound_play(0);
            if (G_sel < 0) G_sel = 3; if (G_sel > 3) G_sel = 0;
        }
        if (input_pressed_ok() && !dbg_sw) {
            if (G_sel < 2) {
                sound_play(1);
                int s = G_sel;
                reset_world(0);
                G_mode = 0x28; G_phase = 0; G_sub = s; G_sel = 0;
                Vi(SL(0x46d298)) = 0; Vi(SL(0x46d174)) = 0;
            } else if (G_sel == 2) { sound_play(1); G_sel = 0; G_sub = 1; }
            else if (G_sel == 3) G_mode = 999;
        }
    } else if (G_sub == 1) options();
    else if (G_sub == 2) {
        pic_draw(0, 0, 0x11);
        if (input_pressed_ok()) { pic_free(); G_sub = 1; G_sel = 6; }
    }
}

/* ---- intro slide show (FUN_00463154): returns 1 while running ---- */
static int intro(void)
{
    #define IDX Vi(SL(0x46d298))
    #define TMR Vi(SL(0x46d174))
    uint16_t fillc = rgb565(0xff, 0xdf, 0xa3), outl = rgb565(0x7e, 0x5b, 0x35);
    uint32_t dur = SL(0x46d094), pic = SL(0x46ce68), txt = SL(0x46ce88), strs = SL(0x46cce4);
    int ret = 1;
    if (TMR == 999) {
        if (!fade_active()) { pic_free(); fade_start(0); music_stop(); return 0; }
    } else {
        if (IDX != 10) TMR--;
        int next = 0;
        if (TMR < 1) next = 1;
        else if (IDX == 10 && !music_busy()) next = 1;
        if (next) {
            IDX++; TMR = Vi(dur + IDX * 4 - 4) * 0x3c;
            if (IDX == 1) play_music_idx(5, 1);
            if (IDX == 8) music_stop();
            if (IDX == 9) play_music_idx(8, 0);
            if (IDX > 10) {
                IDX = 10; TMR = 999; fade_start(1);
                goto draw;
            }
            pic_free();
            int pn = Vi(pic + IDX * 4 - 4);
            if (pn != -1) { char nm[32]; snprintf(nm, sizeof nm, "op%.3d.bmp", pn); pic_load(nm); }
        }
        if (input_pressed_ok()) { TMR = 999; fade_start(1); }
    }
draw:
    if (Vi(pic + IDX * 4 - 4) != -1) pic_draw_rect(0x28, 8, 0, 0, 0xf0, 0xb4);
    {
        int ti = Vi(txt + IDX * 4 - 4);
        const char *a = S(Vu(strs + ti * 4)), *b = S(Vu(strs + ti * 4 + 4));
        if (a) ttf_text_fit(0x38, 200, a, fillc, outl, 250);
        if (b) ttf_text_fit(0x38, 0xd8, b, fillc, outl, 250);
    }
    return ret;
}

/* ---- start / continue (FUN_00462f40, mode 0x28) ---- */
static void start_or_continue(void)
{
    dbg_reset_game();
    if (G_sub == 0 && intro()) return;
    G_phase = 0; G_mode = 0x1e;
    new_game();
    G_mode = 0x1e;
    if (G_sub == 0) play_music_idx(1, 1);
    if (G_sub == 1) {
        FILE *f = ci_fopen(fs_save_path(G_dir), "rb");
        if (f) { size_t n = fread(SAVE, 1, 0x11e4, f); (void)n; fclose(f); G_stage = SV32(0x11a0); }
        play_music_idx(SV32(0x11d4), 1);
    }
    SAVE[10] = 1; SAVE[0x14] = 0; SAVE[0xf] = 0; SAVE[0x10] = 0;
    if (SV32(0x11e0) == 0) SAVE[0x14] = 1;
    if (SV32(0x11e0) == 1) SAVE[0xf] = 1;
    if (SV32(0x11e0) == 2) SAVE[0x10] = 1;
}

/* ---- pause (FUN_00461ee4) ---- */
static void pause_menu(void)
{
    uint8_t *cfg = VMP(SL(0x46d0e8)); int32_t *vol = (int32_t *)(cfg + 0x24);
    int draw = !ui_still;
    if (draw) fill_black();
    /* CONTINUE / SE VOLUME / MUSIC VOLUME / RESET / EXIT: the two volume rows are the port's (left and right change them); the original's
     * "CTRL+R ... RESET" and "ESC ... EXIT" key hints are for the PC keyboard and are left out */
    char row[5][40];
    snprintf(row[0], sizeof row[0], "%s", S(0x4620d4) ? S(0x4620d4) : "CONTINUE");
    snprintf(row[1], sizeof row[1], "%s %3d%%", L("SE VOLUME"), *vol * 10);
    snprintf(row[2], sizeof row[2], "%s %3d%%", L("MUSIC VOLUME"), music_level * 10);
    snprintf(row[3], sizeof row[3], "%s", S(0x4620e8) ? S(0x4620e8) : "RESET");
    snprintf(row[4], sizeof row[4], "%s", S(0x4620f8) ? S(0x4620f8) : "EXIT");
    if (draw) {
        for (int i = 0; i < 5; i++) text(0, 0x38 + i * 0x14, 2, row[i], 1);
        char cur[48]; int w = (int)strlen(row[G_sel]) + 4; if (w > 44) w = 44;
        cur[0] = '<'; memset(cur + 1, ' ', (size_t)w - 2); cur[w - 1] = '>'; cur[w] = 0;
        text(0, 0x38 + G_sel * 0x14, 1, cur, 1);
    }
    if (G_phase == 0) { G_phase = 1; G_sel = 0; }
    if (input_pressed_ok()) {
        INP[0x20] = 1;
        if (G_sel == 0) G_mode = Vi(SL(0x46cbbc));
        else if (G_sel == 3) G_mode = 10;
        else if (G_sel == 4) G_mode = 999;
    }
    if (INP[0x1e] == 1 && INP[0x22] == 0) { INP[0x22] = 1; G_sel = Vi(SL(0x46d2c0)); G_mode = Vi(SL(0x46cbbc)); }
    else if (INP[0x10] == 0) {
        if (IN32(4)) sound_play(0);
        if (IN32(0) && G_sel == 1 && *vol + IN32(0) >= 0 && *vol + IN32(0) <= 10) { sound_play(1); *vol += IN32(0); audio_set_volume(*vol * 10); settings_save(); }
        if (IN32(0) && G_sel == 2 && music_level + IN32(0) >= 0 && music_level + IN32(0) <= 10) { sound_play(1); music_level += IN32(0); music_set_volume(music_level * 10); settings_save(); }
        G_sel += IN32(4);
        if (G_sel < 0) G_sel = 4; if (G_sel > 4) G_sel = 0;
    }
}

/* ---- game over (FUN_00461a44) ---- */
static void game_over(void)
{
    if (G_phase == 0) { G_phase = 1; fade_start(1); }
    else if (G_phase == 1 && !fade_active()) {
        reset_world(0); G_stage = 0; stage_enter(0);
        G_phase = 2; G_sub = 0; G_mode = 100;
        play_music_idx(2, 0);
        fade_start(0);
    }
    if (G_phase == 2) {
        surf(3, 0, 0, 0);
        if (!music_busy() || input_pressed_ok()) { G_phase = 0; G_mode = 10; }
    }
}

/* ---- the frame ---- */
int g_shake;
void game_frame(uint32_t keys)
{
    static int lastm = -1, fr; fr++;
    if (G_mode != lastm) {                                              /* log.txt: every mode change with the time, to line up with the driver's own messages */
        static struct timespec t0; struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); if (!t0.tv_sec) t0 = t;
        long ms = (t.tv_sec - t0.tv_sec) * 1000L + (t.tv_nsec - t0.tv_nsec) / 1000000;
        fprintf(stderr, "mode: %x -> %x f=%d t=%ld.%03ld stage=%d\n", lastm, G_mode, fr, ms / 1000, ms % 1000, G_stage); lastm = G_mode; }
    LI[0][2] = LI[0][3] = 0;
    input_begin(keys);
    dbg_keys_frame(keys);
    int mode = G_mode;
    if (mode == 0x3c || mode == 0x8c) ev_spawn();
    if (G_mode == 0x8c) script_step();
    if (Vi(SL(0x46d028)) != 0 && --Vi(SL(0x46d028)) == 0) {
        for (int i = 0; i < nev; i++) if (EVARR(i)->kind == 4) FUN_00454ef4(i, 0);
    }
    if (G_mode == 10) mode10();
    if (G_mode == 0x1e) { fade_start(0); enter_stage(); }
    frame_update();
    ui_still = ui_screen_still();            /* an unchanged pause / title / options screen is not redrawn (see ui_sig) */
    if (!ui_still) frame_draw();   /* map, sprites, HUD, message box, item screen, z=8 bucket */
    switch (G_mode) {
    case 0x14: title(); break;
    case 0x28: start_or_continue(); break;
    case 100: game_over(); break;
    case 0x82: pause_menu(); break;
    case 0x96: ending_step(); break;
    case 0x78: dbg_menu(); break;
    }
    if (!ui_still) dbg_overlay();
    if (G_mode != 0x82) fade_draw_now();
    if (!((G_mode == 0x14 && G_sub == 1) || G_mode == 0x82 || G_mode == 0x14 || G_mode == 0x28 || G_mode == 10 || G_mode == 100 || G_mode == 0x96 || G_mode == 0x78)
        && INP[0x1e] == 1 && INP[0x22] == 0 && G_mode != 0x1e) {
        Vi(SL(0x46d2c0)) = G_sel; G_sel = 0; Vi(SL(0x46cbbc)) = G_mode; G_mode = 0x82; G_phase = 0;
    }
    dbg_play_step();
    input_end();
}

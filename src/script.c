/* Akuji port: event scripts (FUN_00454ef4 / FUN_0045509c / FUN_00455210) and the message box (FUN_00456038).
 * Written by hand from the decompile: the original code leans on Delphi string lists the generator can't follow.
 * An event's parameter string is "cmd/cmd/..."; each command is "AAAA-CC-..." (CC = 2-digit opcode at chars 6-7), and a command
 * may carry alternatives "1006-03-0003.0000-03-0001" of which the LAST whose leading flag (4 digits) is set wins. */
#include "vmcode.h"
#include "platform.h"
#include "font.h"

#define NL 128
static char *LN[NL]; static int nln, cur;
#define ESCAPED_INDEX Vi(SL(0x46d334))
#define V_TEXTST   Vi(SL(0x46cf28))     /* message box state: 0 off, 1 typing, 2 wait key (\k), 3 wait end (\e), 4 yes/no (\w) */
#define V_TEXTPOS  Vi(SL(0x46cf24))     /* pair index being shown (1-based) */
#define V_TEXTSTART Vi(SL(0x46cc98))    /* first pair of the current page */
#define V_WAIT     Vi(SL(0x46d218))
#define V_EVI      Vi(SL(0x46ce7c))
#define V_SEL      Vi(SL(0x46cf70))
#define V_TYPECNT  Vi(SL(0x46cba4))
#define V_ITEMST   Vi(SL(0x46cd00))
#define FADE       Vi(SL(0x46cb6c))

/* Delphi Copy(s, st, len) as a number / string (1-based) */
static void cps(const char *s, int st, int len, char *out)
{
    int n = (int)strlen(s), k = 0;
    for (int i = st - 1; i < st - 1 + len && i < n && i >= 0; i++) out[k++] = s[i];
    out[k] = 0;
}
static int cpn(const char *s, int st, int len) { char b[64]; cps(s, st, len, b); return atoi(b); }
static int cpc(const char *s, int st) { char b[4]; cps(s, st, 1, b); return b[0]; }

extern int input_pressed_ok(void);
extern void music_play_id(int id, int loop);
extern int music_busy(void);

void fade_start(int dir) { Vi(FADE + 0x10) = 4; FUN_0044dc48(FADE, 0, dir); }
int fade_active(void) { return Vb(FADE + 0xd); }

void script_next(void)                                    /* FUN_0045509c */
{
    G_phase = 0;
    ESCAPED_INDEX++;
    if (nln - 1 < ESCAPED_INDEX) { G_mode = 0x3c; return; }
    V_WAIT = 0;
    char *alt = strdup(LN[ESCAPED_INDEX]);
    char *keep = NULL;
    /* alternatives separated by '.', scanned from the last */
    int n = 1; for (char *c = alt; *c; c++) if (*c == '.') n++;
    char **a = malloc(sizeof(char *) * n); a[0] = alt; int k = 1;
    for (char *c = alt; *c; c++) if (*c == '.') { *c = 0; a[k++] = c + 1; }
    for (int i = n - 1; i >= 0; i--) {
        if (FLAG(cpn(a[i], 1, 4)) == 1) { keep = a[i]; break; }
    }
    char *old = LN[ESCAPED_INDEX];
    LN[ESCAPED_INDEX] = keep ? strdup(keep) : strdup("");
    free(old); free(a); free(alt);
}

int32_t FUN_00454ef4(int32_t ev, int32_t p2)             /* start the script of event `ev` (p2 = delay before the event is re-armed) */
{
    if (G_mode == 0x8c) return 0;
    for (int i = 0; i < nln; i++) free(LN[i]);
    nln = 0;
    const char *p = vm_str(EVARR(ev)->param); if (!p) p = "";
    char *s = strdup(p);
    for (char *t = s, *b = s;; t++) {
        if (*t == '/' || *t == 0) {
            int end = *t == 0; *t = 0;
            if (nln < NL) LN[nln++] = strdup(b);
            b = t + 1; if (end) break;
        }
    }
    free(s);
    SAVE[0xb] = SAVE[0xc] = SAVE[0xd] = SAVE[0xe] = 0;
    ESCAPED_INDEX = -1; V_EVI = ev; Vi(SL(0x46d028)) = p2; V_WAIT = 0;
    G_mode = 0x8c; G_phase = 0; V_TEXTST = 0;
    script_next();
    return 0;
}

/* opcode 0xe's tile write */
extern void tile_set(int layer, int x, int y, int v);

static void write_save(void)
{
    char p[640]; snprintf(p, sizeof p, "%s/data/save.dat", G_dir);
    FILE *f = ci_fopen(p, "wb"); if (!f) return;
    fwrite(SAVE, 1, 0x11e4, f); fclose(f);
}

void script_step(void)                                    /* FUN_00455210 (mode 0x8c, once per frame) */
{
    const char *c = LN[ESCAPED_INDEX];
    if (!c || !*c) { script_next(); return; }
    int op = cpn(c, 6, 2);
    int tw = LI[0][4], th = LI[0][5];
    int32_t evobj = EVARR(V_EVI)->obj;
    switch (op) {
    case 0: case 1:
        if (G_phase == 0) { G_phase = 1; fade_start(1); }
        if (G_phase == 1 && !Vb(FADE + 0xd)) {
            fade_start(0);
            if (op == 0) {
                G_stage = cpn(c, 9, 4);
                SV32(0x11a4) = cpn(c, 0xe, 4) * tw + 0x10;
                SV32(0x11a8) = cpn(c, 0x13, 4) * th + 0x13;
                SV32(0x11ac) = cpn(c, 0x18, 4) * tw;
                SV32(0x11b0) = cpn(c, 0x1d, 4) * th;
                G_mode = 0x1e; G_phase = 0;
            } else {
                SV32(0x11a4) = cpn(c, 9, 4) * tw + 0x10;
                SV32(0x11a8) = cpn(c, 0xe, 4) * th + 0x13;
                SV32(0x11ac) = cpn(c, 0x13, 4) * tw;
                SV32(0x11b0) = cpn(c, 0x18, 4) * th;
                reset_world(2);
                G_phase = 0; G_mode = 0x3c; G_sub = 0;
                LI[0][0] = SV32(0x11ac) * 0x20 + 0x10000; LI[0][1] = SV32(0x11b0) * 0x20 + 0x10000;
                int pl = FUN_004610c4(0, 1, SV32(0x11a4) << 5, SV32(0x11a8) << 5);
                O[pl][0x88 / 4] = 0x10;
                fade_start(0);
            }
        }
        break;
    case 3:
        if (V_TEXTST == 0) {
            V_TEXTST = 1; V_TEXTSTART = 1; V_TEXTPOS = 1;
            int idx = cpn(c, 9, 4); int32_t arr = Vi(SL(0x46d1c8));
            Vi(SL(0x46cb60)) = (arr && idx >= 0 && idx < Vi(arr - 4)) ? Vi(arr + idx * 4) : 0;
        }
        break;
    case 4: FLAG(cpn(c, 9, 4)) = 1; script_next(); break;
    case 5: FLAG(cpn(c, 9, 4)) = 0; script_next(); break;
    case 6:
        if (SV32(0x11c8) < cpn(c, 9, 8)) { SAVE[0xb] = 0; SAVE[0xc] = 1; } else { SAVE[0xb] = 1; SAVE[0xc] = 0; }
        script_next(); break;
    case 7:
        EVARR(V_EVI)->kind = -1; EVARR(V_EVI)->x = -0x20; EVARR(V_EVI)->y = -0x20;
        script_next(); break;
    case 8: FUN_00461400(SL(0x46cb68) + evobj * 0x104, 0); script_next(); break;
    case 9: FUN_00450fd8(0, cpn(c, 9, 4), 1); script_next(); break;
    case 10:
        if (V_ITEMST == 0) item_screen_start();
        break;
    case 11: SV32(0x11c8) += cpn(c, 9, 8); script_next(); break;
    case 12: {
        int id = cpn(c, 9, 3);
        if (cpc(c, 0xf) == '1') SV32(0x11d4) = id;
        music_play_id(id, cpc(c, 0xd) == '0' ? 0 : 1);
        script_next(); break; }
    case 13: {
        SV32(0x11a0) = G_stage;
        SV32(0x11a4) = (O[0][0x78 / 4] - 0x10000) >> 5;
        SV32(0x11a8) = (O[0][0x7c / 4] - 0x10000) >> 5;
        SV32(0x11ac) = (LI[0][0] - 0x10000) >> 5;
        SV32(0x11b0) = (LI[0][1] - 0x10000) >> 5;
        write_save();
        script_next(); break; }
    case 14: tile_set(0, cpn(c, 9, 4), cpn(c, 0xe, 4), cpn(c, 0x13, 3)); script_next(); break;
    case 15: {
        int n = cpn(c, 0xe, 2), ok = 1;
        for (int i = 1; i <= n; i++) {
            int want = cpc(c, (i - 1) * 6 + 0x11) == '1';
            if (FLAG(cpn(c, (i - 1) * 6 + 0x12, 4)) != want) { ok = 0; break; }
        }
        if (ok) FLAG(cpn(c, 9, 4)) = 1;
        script_next(); break; }
    case 16: O[evobj][8] = cpn(c, 9, 3); script_next(); break;
    case 17:
        V_WAIT++;
        if (cpn(c, 9, 6) < V_WAIT) script_next();
        break;
    case 0x50:
        if (G_phase == 1 && !music_busy()) { G_phase = 2; fade_start(1); }
        if (G_phase == 0) {
            G_phase = 1;
            FUN_00450fd8(0, 0x10, 1);
            music_play_id(11, 0);
            FUN_00461400(SL(0x46cb68) + evobj * 0x104, 0);
        }
        if (G_phase == 2 && !Vb(FADE + 0xd)) {
            fade_start(0);
            reset_world(0);
            ending_begin();
        }
        break;
    case 99: script_next(); break;
    default: break;                                   /* unknown opcodes stall like the original */
    }
}

/* ---- message box ---- */
static void box(int x0, int y0, int rows, int cols)       /* FUN_0044de3c: 3x3 frame from sys.bmp (0,0) */
{
    Image *sys = SURF[1]; if (!sys) return;
#define CELL8(sx, sy, dx, dy) gfx_blit(sys, sx, sy, 8, 8, dx, dy, 0)
    CELL8(0, 0, x0, y0); CELL8(16, 0, x0 + cols * 8, y0);
    CELL8(0, 16, x0, y0 + rows * 8); CELL8(16, 16, x0 + cols * 8, y0 + rows * 8);
    for (int i = 1; i < cols; i++) { CELL8(8, 0, x0 + i * 8, y0); CELL8(8, 16, x0 + i * 8, y0 + rows * 8); }
    for (int j = 1; j < rows; j++) {
        for (int i = 1; i < cols; i++) CELL8(8, 8, x0 + i * 8, y0 + j * 8);
        CELL8(0, 8, x0, y0 + j * 8); CELL8(16, 8, x0 + cols * 8, y0 + j * 8);
    }
#undef CELL8
}
void ui_box(int x0, int y0, int rows, int cols) { box(x0, y0, rows, cols); }

int msg_box_y(void)                                       /* the box sits at the bottom while the hero is in the top half */
{
    int32_t spr = FUN_0044cfb8(0, O[0][4]);
    return Vi(spr + 0x30) < 0x79 ? 0x88 : 0;
}

static int cur_x, cur_idx, cur_cnt;
static const int CURX[6] = {0, 0x10, 0x20, 0x10, 0, 0x10};
static void blink(int by, int sel_x, int sy, int sh, int sx_off)   /* small animated marker from sys.bmp */
{
    (void)by; (void)sel_x; (void)sy; (void)sh; (void)sx_off;
}

#define WHITE  rgb565(255, 255, 255)
#define OUTLN  rgb565(0, 0x54, 0x73)

void msgbox_step_draw(void)                               /* FUN_00456038 */
{
    int st = V_TEXTST; if (!st) return;
    const char *tx = vm_str(Vi(SL(0x46cb60))); if (!tx) tx = "";
    char lines[3][96] = {"", "", ""}; int nl = 0;
    for (int i = V_TEXTSTART; i <= V_TEXTPOS; i++) {
        char pr[8]; cps(tx, i * 2 - 1, 2, pr);
        if (!strcmp(pr, "\\w")) { V_TEXTST = 4; break; }
        if (!strcmp(pr, "\\e")) { V_TEXTST = 3; break; }
        if (!strcmp(pr, "\\k")) { V_TEXTST = 2; break; }
        if (!strcmp(pr, "\\n")) { nl++; if (nl > 2) nl = 2; }
        else if (strlen(lines[nl]) + 2 < sizeof lines[nl]) strcat(lines[nl], pr);
    }
    int by = msg_box_y();
    box(0x30, by + 0x10, 8, 0x1b);
    for (int i = 0; i < 3; i++) ttf_text(0x3c, by + 0x1c + 0x10 * i, lines[i], WHITE, OUTLN);
    Image *sys = SURF[1];
    switch (V_TEXTST) {
    case 1:
        V_TYPECNT++;
        if (V_TYPECNT > 2 || IN32(4) != 0 || INP[0x1c] == 1 || INP[0x1d] == 1) {
            V_TYPECNT = 0;
            char pr[8]; cps(tx, V_TEXTPOS * 2 - 1, 2, pr);
            if (strcmp(pr, "\x81@")) sound_play(0);
            V_TEXTPOS++;
        }
        break;
    case 2:
        if (G_phase == 0) { G_phase = 1; cur_cnt = 0; cur_idx = 0; }
        if (++cur_cnt > 4) { cur_cnt = 0; cur_idx = (cur_idx + 1) % 6; cur_x = CURX[cur_idx]; }
        if (sys) gfx_blit(sys, cur_x + 0x20, 0, 0x10, 0x10, 0xf8, by + 0x40, 1);
        if ((IN32(4) != 0 && INP[0x10] == 0) || input_pressed_ok()) {
            G_phase = 0; V_TEXTPOS++; V_TEXTSTART = V_TEXTPOS; V_TEXTST = 1;
        }
        break;
    case 3:
        if ((IN32(0) != 0 && INP[0x10] == 0) || (IN32(4) != 0 && INP[0x10] == 0) || input_pressed_ok()) {
            V_TEXTST = 0; script_next();
        }
        break;
    case 4:
        if (G_phase == 0) { sound_play(0xd); V_SEL = 0; G_phase = 1; cur_cnt = 0; cur_idx = 0; }
        if (IN32(0) != 0 && INP[0x10] == 0) {
            sound_play(0); V_SEL += IN32(0);
            if (V_SEL < 0) V_SEL = 0; if (V_SEL > 1) V_SEL = 1;
        }
        if (++cur_cnt > 8) { cur_cnt = 0; cur_idx = (cur_idx + 1) & 1; cur_x = cur_idx << 4; }
        ttf_text(0x70, by + 0x3c, "Yes         No", WHITE, OUTLN);
        if (sys) gfx_blit(sys, cur_x + 0x20, 0x10, 0x10, 0x10, V_SEL * 0x34 + 0x60, by + 0x3c, 1);
        if (input_pressed_ok()) {
            sound_play(1);
            if (V_SEL == 0) { SAVE[0xd] = 1; SAVE[0xe] = 0; } else { SAVE[0xd] = 0; SAVE[0xe] = 1; }
            V_TEXTST = 0; script_next();
        }
        break;
    }
    (void)blink;
}

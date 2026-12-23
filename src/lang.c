/* Akuji port: language packs (see lang.h) */
#define _GNU_SOURCE
#include "game.h"
#include "lang.h"
#include "overlay.h"
#include "font.h"
#include "sjis_table.h"
#include <ctype.h>
#include <strings.h>

const LangInfo LANGS[] = {
    { "en", "English", "English" }, { "de", "Deutsch", "Deutsch" }, { "es", "Español", "Espanol" }, { "fr", "Français", "Francais" },
    { "it", "Italiano", "Italiano" }, { "pl", "Polski", "Polski" }, { "pt_BR", "Português (BR)", "Portugues (BR)" },
    { "ru", "Русский", "Russian" }, { "tr", "Türkçe", "Turkce" }, { "zh_CN", "简体中文", "Chinese" }, { "ja", "日本語", "Japanese" },
};
const int NLANGS = (int)(sizeof LANGS / sizeof LANGS[0]);

typedef struct { char *k, *v; } Pair;
typedef struct { int no, idx; char *v; } TkEnt;
static Pair *ui; static int nui, cap_ui;
static TkEnt *tk; static int ntk, cap_tk;
static char langdir[640]; static int cur = 0; static int avail[16];
typedef struct { uint32_t addr; const char *v; } AddrEnt;
#define AM_N 1024
static AddrEnt AM[AM_N];                       /* address of a string constant of the program -> text to show */

/* ---- Shift-JIS ---- */
size_t sjis_to_utf8(const char *in, char *out, size_t cap)
{
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && o + 5 < cap; ) {
        int cp = '?', n = 1;
        if (*p < 0x80) cp = *p;
        else if (*p >= 0xa1 && *p <= 0xdf) cp = 0xff61 + (*p - 0xa1);
        else if (((*p >= 0x81 && *p <= 0x9f) || (*p >= 0xe0 && *p <= 0xfc)) && p[1] >= 0x40 && p[1] <= 0xfc) {
            int lr = *p <= 0x9f ? *p - 0x81 : *p - 0xe0 + 31;
            int u = SJIS2U[lr][p[1] - 0x40]; cp = u ? u : '?'; n = 2;
        }
        o += (size_t)utf8_put(out + o, cp); p += n;
    }
    out[o] = 0; return o;
}
static int has_high(const char *s) { for (; *s; s++) if ((unsigned char)*s >= 0x80) return 1; return 0; }

/* ---- packs ---- */
static void trim(char *s)
{
    char *a = s; while (*a == ' ' || *a == '\t') a++;
    memmove(s, a, strlen(a) + 1);
    size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n')) s[--n] = 0;
}
static void pack_clear(void)
{
    for (int i = 0; i < nui; i++) { free(ui[i].k); free(ui[i].v); } nui = 0;
    for (int i = 0; i < ntk; i++) free(tk[i].v); ntk = 0;
}
static int pack_load(const char *code)
{
    pack_clear();
    char p[900]; snprintf(p, sizeof p, "%s/%s.txt", langdir, code);
    FILE *f = fopen(p, "rb"); if (!f) return -1;
    char line[2048]; int sec = 0, stage = 0;
    while (fgets(line, sizeof line, f)) {
        trim(line);
        if (!line[0] || line[0] == '#' || line[0] == '@') continue;
        if (!strncmp(line, "[ui]", 4)) { sec = 1; continue; }
        if (!strncmp(line, "[tk", 3) && isdigit((unsigned char)line[3])) { sec = 2; stage = atoi(line + 3); continue; }
        char *eq = strstr(line, " = "); if (!eq) continue;
        *eq = 0; char *k = line, *v = eq + 3; trim(k); trim(v);
        if (sec == 1) {
            if (nui == cap_ui) { cap_ui = cap_ui ? cap_ui * 2 : 128; ui = realloc(ui, (size_t)cap_ui * sizeof *ui); }
            ui[nui].k = strdup(k); ui[nui].v = strdup(v); nui++;
        } else if (sec == 2) {
            if (ntk == cap_tk) { cap_tk = cap_tk ? cap_tk * 2 : 256; tk = realloc(tk, (size_t)cap_tk * sizeof *tk); }
            tk[ntk].no = stage; tk[ntk].idx = atoi(k); tk[ntk].v = strdup(v); ntk++;
        }
    }
    fclose(f); return 0;
}
static int pack_exists(const char *code)
{
    char p[900]; snprintf(p, sizeof p, "%s/%s.txt", langdir, code);
    FILE *f = fopen(p, "rb"); if (!f) return 0; fclose(f); return 1;
}

/* ---- address map for the program's string constants ---- */
static void am_put(uint32_t a, const char *v)
{
    unsigned h = (a >> 2) * 2654435761u >> 22 & (AM_N - 1);
    while (AM[h].addr && AM[h].addr != a) h = (h + 1) & (AM_N - 1);
    AM[h].addr = a; AM[h].v = v;
}
static const char *am_get(uint32_t a)
{
    unsigned h = (a >> 2) * 2654435761u >> 22 & (AM_N - 1);
    for (int n = 0; n < AM_N && AM[h].addr; n++, h = (h + 1) & (AM_N - 1)) if (AM[h].addr == a) return AM[h].v;
    return NULL;
}
static void am_build(void)
{
    memset(AM, 0, sizeof AM);
    for (uint32_t a = 0x451000; a < 0x468000; a += 4) {            /* Delphi string constants: refcount -1, length, text, NUL */
        if (Vu(a) != 0xffffffffu) continue;
        uint32_t n = Vu(a + 4); if (n == 0 || n > 200 || Vb(a + 8 + n) != 0) continue;
        const char *s = (const char *)VMP(a + 8);
        if (cur != 0 && !has_high(s)) {                             /* a translation for this text? (also in Japanese: the program's menu words are English) */
            char key[256]; snprintf(key, sizeof key, "%s", s); trim(key);
            int hit = 0; for (int i = 0; i < nui; i++) if (!strcmp(ui[i].k, key)) { am_put(a + 8, ui[i].v); hit = 1; break; }
            if (getenv("AKUJI_LANGDEBUG") && !hit) fprintf(stderr, "lang: no text for %06x [%s]\n", a + 8, key);
        } else if (lang_is_japanese()) {
            char *u = malloc(n * 3 + 8); sjis_to_utf8(s, u, n * 3 + 8); am_put(a + 8, u);
        }
        a += (n + 8) & ~3u;
    }
}

const char *lang_vm_string(uint32_t addr, const char *raw)
{
    if (addr < 0x451000 || addr >= 0x468000) return NULL;
    (void)raw; return am_get(addr);
}
int lang_is_japanese(void) { return !strcmp(LANGS[cur].code, "ja"); }
int lang_current(void) { return cur; }
int lang_ttf_menus(void) { return cur != 0; }

const char *L(const char *english)
{
    if (cur == 0) return english;
    if (lang_is_japanese() && !strcmp(english, "[%s] is discovered!")) {      /* the original's own words, from the program */
        static char tpl[200]; const char *a = vm_str(0x4568b0), *b = vm_str(0x4568bc);
        if (a && b) { snprintf(tpl, sizeof tpl, "%s%%s%s", a, b); return tpl; }
    }
    for (int i = 0; i < nui; i++) if (!strcmp(ui[i].k, english)) return ui[i].v;
    return english;
}
const char *lang_tk(int stage, int line)
{
    for (int i = 0; i < ntk; i++) if (tk[i].no == stage && tk[i].idx == line) return tk[i].v;
    return NULL;
}

/* ---- selection ---- */
void lang_init(const char *exedir)
{
    snprintf(langdir, sizeof langdir, "%s/lang", exedir);
    { char p[700]; snprintf(p, sizeof p, "%s/zh_CN.ttf", langdir); font_init_cjk(p, 0); snprintf(p, sizeof p, "%s/ja.ttf", langdir); font_init_cjk(p, 1); }
    for (int i = 0; i < NLANGS; i++) avail[i] = 0;
    avail[0] = 1;
    for (int i = 1; i < NLANGS; i++) {
        if (!strcmp(LANGS[i].code, "ja")) avail[i] = ovl_can_japanese() && font_has_cjk(1);
        else avail[i] = pack_exists(LANGS[i].code) && (strcmp(LANGS[i].code, "zh_CN") || font_has_cjk(0));
    }
}
int lang_available(int i) { return i >= 0 && i < NLANGS && avail[i]; }
const char *lang_name(int i)
{
    if (!strcmp(LANGS[i].code, "zh_CN") || !strcmp(LANGS[i].code, "ja")) return font_has_cjk(!strcmp(LANGS[i].code, "ja")) ? LANGS[i].name : LANGS[i].plain;
    return LANGS[i].name;
}
void lang_set(int i)
{
    if (!lang_available(i)) i = 0;
    cur = i;
    int ja = lang_is_japanese();
    ovl_select(!ja); font_cjk_prefer(ja);
    if (pack_load(LANGS[i].code) && i != 0 && !ja) pack_clear();
    if (i == 0 && !nui && !ntk) pack_load("en");
    am_build();
}
void lang_set_code(const char *code)
{
    for (int i = 0; i < NLANGS; i++) if (!strcmp(LANGS[i].code, code)) { lang_set(i); return; }
    lang_set(0);
}

/* Akuji port: languages. The game's text is English (our overlay of the Do-jin Nyuu translation) or the original Japanese; the other languages are
 * unofficial translation packs, lang/<code>.txt next to the program. A pack lists the dialogue by stage and line, and the program's own words
 * (menus, intro and ending, item names) by their English text. */
#ifndef LANG_H
#define LANG_H
#include <stdint.h>
typedef struct { const char *code, *name, *plain; } LangInfo;   /* name: in its own letters; plain: for when the font cannot draw them */
extern const LangInfo LANGS[];
extern const int NLANGS;
void lang_init(const char *exedir);                 /* finds the packs */
int  lang_available(int i);
int  lang_current(void);
void lang_set(int i);                               /* switches overlay, pictures and text */
void lang_set_code(const char *code);
const char *lang_name(int i);                       /* what to show in the options */
const char *L(const char *english);                 /* the port's own words in the current language */
const char *lang_tk(int stage, int line);           /* translated dialogue line or NULL */
const char *lang_vm_string(uint32_t addr, const char *raw);   /* hook behind vm_str: translation, or the Japanese turned into UTF-8 */
int  lang_ttf_menus(void);                          /* 1 when menu words must be drawn with the TTF font (accents, Cyrillic, ...) */
size_t sjis_to_utf8(const char *in, char *out, size_t cap);
int  lang_is_japanese(void);
#endif

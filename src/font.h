/* Akuji port: TrueType text for the message box (the original draws MS Gothic 10pt through GDI) */
#ifndef FONT_H
#define FONT_H
#include <stdint.h>
int  font_init(const char *ttf_path);                 /* 0 = ok; without a font, text is skipped */
/* draw a line; (x,y) = top-left of the text cell; 1px outline like the original (4 offset draws + centre) */
void font_warm(void);
void ttf_text(int x, int y, const char *s, uint16_t fill, uint16_t outline);
int  font_has_cjk(int slot);                            /* 1 when a font with Chinese/Japanese letters is loaded */
int  ttf_width(const char *s);
int  ttf_width_fit(const char *s, int maxw);          /* width after squeezing to maxw (as ttf_text_fit draws it) */
void ttf_text_fit(int x, int y, const char *s, uint16_t fill, uint16_t outline, int maxw);
int  font_init_cjk(const char *ttf_path, int slot);   /* slot 0 = Chinese, 1 = Japanese */
void font_cjk_prefer(int slot);                        /* which one answers first for letters both have */
int  utf8_next(const char **p);                      /* next code point, 0 at the end */
int  utf8_put(char *out, int cp);                    /* appends the UTF-8 bytes, returns their number */
#endif

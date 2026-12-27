/* Akuji port: host test backend. No window: keys come from the AKUJI_KEYS script ("frame:mask,frame:mask,...": the mask
 * holds from that frame on), frames are optionally dumped with AKUJI_DUMP=<dir> every AKUJI_DUMP_EVERY frames. */
#include "platform.h"
#include "gfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static long frame;
static struct { long f; uint32_t m; } script[256]; static int nscript;

void plat_init(void)
{
    const char *s = getenv("AKUJI_KEYS");
    while (s && *s && nscript < 256) {
        char *e; long f = strtol(s, &e, 10); if (*e != ':') break;
        uint32_t m = (uint32_t)strtoul(e + 1, &e, 0);
        script[nscript].f = f; script[nscript++].m = m;
        if (*e == ',') e++; s = e;
    }
}
void plat_present(const uint16_t *fb) { (void)fb; }
uint32_t plat_keys(void)
{
    uint32_t m = 0;
    static uint32_t rs, rkeys; static int fuzz = -1;
    if (fuzz < 0) { const char *f = getenv("AKUJI_FUZZ"); fuzz = f ? atoi(f) : 0; rs = (uint32_t)fuzz * 2654435761u + 1; }
    if (fuzz) {                       /* random walk: hold a random key set for 6..40 frames */
        if (frame % 6 == 0 && ((rs = rs * 1103515245u + 12345u) >> 16) % 4 == 0) {
            uint32_t r = (rs = rs * 1103515245u + 12345u) >> 8;
            rkeys = 0;
            if (r & 1) rkeys |= PK_LEFT; if (r & 2) rkeys |= PK_RIGHT; if (r & 4) rkeys |= PK_UP; if (r & 8) rkeys |= PK_DOWN;
            if (r & 16) rkeys |= PK_JUMP; if (r & 32) rkeys |= PK_FIRE;
            if (getenv("AKUJI_FUZZMENU") && (r & 0x3c0) == 0) rkeys |= PK_PAUSE;      /* test: now and then START, so pause / reset / continue are exercised too */
        }
        frame++; return rkeys;
    }
    for (int i = 0; i < nscript; i++) if (script[i].f <= frame) m = script[i].m;
    frame++;
    return m;
}
void plat_wait_frame(void) {}
int  plat_quit_requested(void) { return 0; }
void plat_shutdown(void) {}
void audio_init(const char *d) { (void)d; }
void audio_shutdown(void) {}
void sound_play(int id) { (void)id; }
void audio_set_volume(int v) { (void)v; }
void audio_lock(void) {}
void audio_unlock(void) {}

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
void music_play(int id, int loop) { (void)id; (void)loop; }
void music_stop(void) {}
void audio_set_volume(int v) { (void)v; }

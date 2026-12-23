/* Akuji port: music (placeholder until the MIDI renderer lands). Plays nothing but keeps the timing the original code waits on. */
#include <stdio.h>
#include <string.h>
#include "platform.h"
static char cur[32], saved[32]; static int busy_frames, loop_cur;
static int len_for(const char *n)                 /* nominal length in frames for the one-shot jingles */
{
    if (!strcmp(n, "itemget")) return 3 * 60;
    if (!strcmp(n, "gameover")) return 6 * 60;
    if (!strncmp(n, "end", 3)) return 20 * 60;
    if (!strncmp(n, "open", 4)) return 20 * 60;
    if (!strcmp(n, "soulget")) return 3 * 60;
    if (!strcmp(n, "init")) return 4 * 60;
    return 8 * 60;
}
void music_mix(int16_t *out, int frames) { (void)out; (void)frames; }
void music_play_name(const char *name, int loop)
{
    snprintf(cur, sizeof cur, "%s", name); loop_cur = loop; busy_frames = loop ? 0x7fffffff : len_for(name);
}
void music_play(int id, int loop) { (void)id; (void)loop; }
void music_stop(void) { cur[0] = 0; busy_frames = 0; }
void music_frame(void) { if (busy_frames > 0 && busy_frames != 0x7fffffff) busy_frames--; }
int music_busy(void) { return busy_frames > 0; }
void music_remember(void) { snprintf(saved, sizeof saved, "%s", cur); }
void music_restore(void) { if (saved[0]) music_play_name(saved, 1); else music_stop(); }

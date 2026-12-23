/* Akuji port: music (placeholder until the MIDI renderer lands) */
#include "platform.h"
void music_mix(int16_t *out, int frames) { (void)out; (void)frames; }
void music_play(int id, int loop) { (void)id; (void)loop; }
void music_stop(void) {}

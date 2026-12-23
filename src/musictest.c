/* musictest <gamedir> <soundfont> <tune> <seconds> <out.wav>: renders a tune offline (no sound card) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
char G_dir[512];
int music_init(const char *); void music_play_name(const char *, int); void music_mix(int16_t *, int); void music_frame(void); int music_busy(void);
void audio_lock(void) {} void audio_unlock(void) {}
int main(int argc, char **argv)
{
    if (argc < 6) return 2;
    snprintf(G_dir, sizeof G_dir, "%s", argv[1]);
    if (music_init(argv[2])) { fprintf(stderr, "no soundfont\n"); return 1; }
    music_play_name(argv[3], 0);
    int secs = atoi(argv[4]); int total = secs * 48000;
    int16_t *buf = calloc(total * 2, 2);
    for (int done = 0; done < total; done += 800) { music_mix(buf + done * 2, 800); music_frame(); }
    double e = 0; int pk = 0, nz = 0, busy_at_end = music_busy();
    for (int i = 0; i < total * 2; i++) { int v = abs(buf[i]); if (v > pk) pk = v; e += (double)buf[i] * buf[i]; if (buf[i]) nz++; }
    printf("peak %d rms %.0f nonzero %.1f%% busy_at_end=%d\n", pk, sqrt(e / (total * 2)), 100.0 * nz / (total * 2), busy_at_end);
    FILE *f = fopen(argv[5], "wb"); uint32_t dl = total * 4, sr = 48000, br = 48000 * 4; uint16_t ch = 2, bits = 16, fmt = 1, ba = 4; uint32_t r = 36 + dl, s16 = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&r, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&s16, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
    fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&dl, 4, 1, f); fwrite(buf, 4, total, f); fclose(f);
    return 0;
}

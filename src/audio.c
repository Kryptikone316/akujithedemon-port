/* Akuji port: sound effects mixer for the device. The game's WAV effects (8/16-bit PCM, 11-22 kHz mono) are converted to 48 kHz
 * on load and mixed by a pump thread into the vendor audio ring (hwaudio). Music hooks are in music.c. */
#include "platform.h"
#include "sf3500/hwaudio.h"
#include "fs.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define NSE 0x39
static const char *SE_NAME[NSE] = {
    "pi", "ok", "ng", "jump", "yuka01", "shot01", "power01", "shot02", "yuka02", "pon01", "pon02", "voice01", "voice02", "kakunin",
    "kachi01", "kin01", "get01", "hit01", "bom01", "power02", "kachi02", "puu01", "bom02", "shot03", "open01", "shot04", "jump02",
    "yuka03", "puu02", "voice03", "shot05", "water01", "open02", "jump03", "bom03", "voice04", "voice05", "power03", "shot06",
    "kachi03", "water02", "voice06", "yuka04", "shot07", "bell", "pi02", "shot08", "move01", "bom04", "bom05", "shot09", "kachi04",
    "shot10", "run", "kodou", "voice07", "get02" };
typedef struct { int16_t *d; int n; } Snd;
static Snd SE[NSE + 8];
static struct { int id, pos; } VOICE[12];
static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_t thr; static volatile int running;
static int se_vol = 100;                         /* percent */
void music_mix(int16_t *out, int frames);        /* music.c: adds into out */

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t rd16(const uint8_t *p) { return p[0] | p[1] << 8; }

static int load_wav(const char *path, Snd *s)
{
    FILE *f = ci_fopen(path, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) { fclose(f); free(b); return -1; } fclose(f);
    int bits = 8, ch = 1, rate = 11025; const uint8_t *data = NULL; uint32_t dlen = 0;
    for (long p = 12; p + 8 <= n;) {
        uint32_t len = rd32(b + p + 4);
        if (!memcmp(b + p, "fmt ", 4)) { ch = rd16(b + p + 10); rate = (int)rd32(b + p + 12); bits = rd16(b + p + 22); }
        if (!memcmp(b + p, "data", 4)) { data = b + p + 8; dlen = len; if (p + 8 + len > (uint32_t)n) dlen = n - p - 8; break; }
        p += 8 + len + (len & 1);
    }
    if (!data || ch < 1 || (bits != 8 && bits != 16)) { free(b); return -1; }
    int frames = dlen / (ch * bits / 8);
    long out = (long)frames * HWAUDIO_RATE / rate;
    int16_t *o = malloc(out * sizeof(int16_t));
    for (long i = 0; i < out; i++) {
        uint64_t pos = (uint64_t)i * rate * 65536 / HWAUDIO_RATE;          /* 16.16 fixed point: no floating point on this handheld */
        int i0 = (int)(pos >> 16), i1 = i0 + 1 < frames ? i0 + 1 : i0, fr = (int)(pos & 0xffff);
        int v[2];
        for (int k = 0; k < 2; k++) {
            int idx = k == 0 ? i0 : i1;
            int x = bits == 8 ? (data[idx * ch] - 128) << 8 : (int16_t)rd16(data + idx * ch * 2);
            v[k] = x;
        }
        o[i] = (int16_t)(v[0] + (int)(((int64_t)(v[1] - v[0]) * fr) >> 16));
    }
    free(b); s->d = o; s->n = (int)out; return 0;
}

void sound_play(int id)
{
    if (id < 0 || id >= NSE || !SE[id].d) return;
    pthread_mutex_lock(&mtx);
    int slot = -1;
    for (int i = 0; i < 12; i++) if (!VOICE[i].id) { slot = i; break; }
    if (slot < 0) slot = 0;
    VOICE[slot].id = id + 1; VOICE[slot].pos = 0;
    pthread_mutex_unlock(&mtx);
}
void audio_lock(void) { pthread_mutex_lock(&mtx); }
void audio_unlock(void) { pthread_mutex_unlock(&mtx); }
void audio_set_volume(int v) { se_vol = v < 0 ? 0 : v > 100 ? 100 : v; }

static void sfx_mix(int16_t *out, int frames)
{
    for (int v = 0; v < 12; v++) {
        if (!VOICE[v].id) continue;
        Snd *s = &SE[VOICE[v].id - 1];
        int n = s->n - VOICE[v].pos; if (n > frames) n = frames;
        for (int i = 0; i < n; i++) {
            int x = s->d[VOICE[v].pos + i] * se_vol / 100;
            int l = out[i * 2] + x, r = out[i * 2 + 1] + x;
            out[i * 2] = l > 32767 ? 32767 : l < -32768 ? -32768 : l; out[i * 2 + 1] = r > 32767 ? 32767 : r < -32768 ? -32768 : r;
        }
        VOICE[v].pos += n; if (VOICE[v].pos >= s->n) VOICE[v].id = 0;
    }
}

#define MAXB HWAUDIO_RING_SOFT_CAP
static void *pump(void *u)
{
    (void)u;
    struct timespec t0, nx; clock_gettime(CLOCK_MONOTONIC, &t0); nx = t0;
    long long produced = 0; int16_t *mix = malloc((size_t)MAXB * 4);
    while (running) {
        nx.tv_nsec += 20000000L; if (nx.tv_nsec >= 1000000000L) { nx.tv_nsec -= 1000000000L; nx.tv_sec++; }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &nx, NULL);
        struct timespec now; clock_gettime(CLOCK_MONOTONIC, &now);
        long long el = (long long)(now.tv_sec - t0.tv_sec) * 1000000000LL + (now.tv_nsec - t0.tv_nsec);
        long long want = el * HWAUDIO_RATE / 1000000000LL - produced;
        if (want > MAXB) { produced = el * HWAUDIO_RATE / 1000000000LL - MAXB; want = MAXB; }
        if (want <= 0) continue;
        memset(mix, 0, (size_t)want * 4);
        pthread_mutex_lock(&mtx);
        music_mix(mix, (int)want);
        sfx_mix(mix, (int)want);
        pthread_mutex_unlock(&mtx);
        produced += hwaudio_write(mix, (int)want);
    }
    free(mix);
    return NULL;
}

void audio_init(const char *dir)
{
    char p[640];
    for (int i = 0; i < NSE; i++) { snprintf(p, sizeof p, "%s/wav/%s.wav", dir, SE_NAME[i]); load_wav(p, &SE[i]); }
    hwaudio_init();
    running = 1; pthread_create(&thr, NULL, pump, NULL);
}
void audio_shutdown(void) { if (running) { running = 0; pthread_join(thr, NULL); } hwaudio_deinit(); }

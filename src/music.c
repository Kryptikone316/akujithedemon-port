/* Akuji port: MIDI music through TinySoundFont (General MIDI SoundFont) + TinyMidiLoader.
 * The game's tunes are the player's own midi/<name>.mid files. The synth runs inside the audio pump (music_mix, 48 kHz stereo, rendered at 32 kHz and
 * stretched); music_busy() is frame-counted (60 per second) so that scripts wait for a one-shot tune the same way on every platform. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "fs.h"
#define TSF_IMPLEMENTATION
#define TSF_NO_STDIO
#include "third_party/tsf.h"
#define TML_IMPLEMENTATION
#define TML_NO_STDIO
#include "third_party/tml.h"

#define MUSIC_RATE 32000
#define MUSIC_VOICES 40
extern char G_dir[512];
void audio_lock(void); void audio_unlock(void);

static tsf *synth; static tml_message *song; static const tml_message *cursor;
static unsigned long long at_frame; static int loop_cur;
static char cur[32], saved[32]; static int busy_frames;
static int vol_music = 80;                           /* percent */
void music_set_volume(int pct) { vol_music = pct < 0 ? 0 : pct > 100 ? 100 : pct; }

static void midi_event(const tml_message *m)
{
    switch (m->type) {
    case TML_PROGRAM_CHANGE: tsf_channel_set_presetnumber(synth, m->channel, m->program, m->channel == 9); break;
    case TML_NOTE_ON: tsf_channel_note_on(synth, m->channel, m->key, m->velocity / 127.0f); break;
    case TML_NOTE_OFF: tsf_channel_note_off(synth, m->channel, m->key); break;
    case TML_PITCH_BEND: tsf_channel_set_pitchwheel(synth, m->channel, m->pitch_bend); break;
    case TML_CONTROL_CHANGE: tsf_channel_midi_control(synth, m->channel, m->control, m->control_value); break;
    default: break;
    }
}
static void synth_reset(void)
{
    tsf_reset(synth);
    for (int c = 0; c < 16; c++) { tsf_channel_set_presetnumber(synth, c, 0, c == 9); tsf_channel_midi_control(synth, c, 7, 100); }
}
int music_init(const char *sf2)
{
    FILE *f = fopen(sf2, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    void *b = malloc(n); if (!b || fread(b, 1, n, f) != (size_t)n) { fclose(f); free(b); return -1; }
    fclose(f);
    synth = tsf_load_memory(b, (int)n); free(b);
    if (!synth) return -1;
    tsf_set_output(synth, TSF_STEREO_INTERLEAVED, MUSIC_RATE, -3.0f);
    tsf_set_max_voices(synth, MUSIC_VOICES);
    synth_reset();
    return 0;
}

/* source frames come from the synth in blocks of 64 at 32 kHz; the pump wants 48 kHz: linear stretch */
static short blk[64 * 2]; static int blk_n, blk_i, tail; static short p0[2], p1[2]; static int frac;   /* position between two source frames in 1/48000 units (exact, integers only) */
static int next_src(short *o)
{
    if (blk_i >= blk_n) {
        unsigned msec = (unsigned)(at_frame * 1000 / MUSIC_RATE);
        while (cursor && cursor->time <= msec) { midi_event(cursor); cursor = cursor->next; }
        if (!cursor) {
            if (loop_cur) { synth_reset(); cursor = song; at_frame = 0; tail = 0; }
            else if (++tail > MUSIC_RATE / 64) return 0;               /* one second for the last notes to ring out */
        }
        tsf_render_short(synth, blk, 64, 0); blk_n = 64; blk_i = 0; at_frame += 64;
    }
    o[0] = blk[2 * blk_i]; o[1] = blk[2 * blk_i + 1]; blk_i++;
    return 1;
}
void music_mix(int16_t *out, int frames)
{
    if (!synth || !song) return;
    for (int i = 0; i < frames; i++) {
        frac += MUSIC_RATE;
        while (frac >= 48000) {
            frac -= 48000; p0[0] = p1[0]; p0[1] = p1[1];
            if (!next_src(p1)) { p1[0] = p1[1] = 0; }
        }
        int w = (int)((uint32_t)frac * 65536u / 48000u);                  /* weight of p1, 16 bits */
        int l = (p0[0] + (int)(((int64_t)(p1[0] - p0[0]) * w) >> 16)) * vol_music / 100, r = (p0[1] + (int)(((int64_t)(p1[1] - p0[1]) * w) >> 16)) * vol_music / 100;
        int L = out[i * 2] + l, R = out[i * 2 + 1] + r;
        out[i * 2] = L > 32767 ? 32767 : L < -32768 ? -32768 : L;
        out[i * 2 + 1] = R > 32767 ? 32767 : R < -32768 ? -32768 : R;
    }
}

static void load_song(const char *name)
{
    if (song) { tml_free(song); song = NULL; cursor = NULL; }
    char p[640]; snprintf(p, sizeof p, "%s/midi/%s.mid", G_dir, name);
    FILE *f = ci_fopen(p, "rb");
    if (!f) { fprintf(stderr, "music: %s not found\n", p); return; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *d = malloc(n);
    if (d && fread(d, 1, n, f) == (size_t)n) song = tml_load_memory(d, (int)n);
    free(d); fclose(f);
}

void music_play_name(const char *name, int loop)
{
    for (const char *c = name; *c; c++) if (*c == '\\' || *c == '/') name = c + 1;        /* the game's names are "midi\\init" */
    snprintf(cur, sizeof cur, "%s", name); loop_cur = loop;
    audio_lock();
    load_song(name);
    unsigned length = 0;
    if (song) tml_get_info(song, NULL, NULL, NULL, NULL, &length);
    if (song && synth) { synth_reset(); cursor = song; at_frame = 0; blk_n = blk_i = 0; tail = 0; frac = 0; p0[0] = p0[1] = p1[0] = p1[1] = 0; }
    audio_unlock();
    fprintf(stderr, "music: %s %s%s\n", name, song ? "playing" : "NOT LOADED", loop ? " (loop)" : "");
    busy_frames = loop ? 0x7fffffff : (int)(length * 60u / 1000u) + 30;
    if (!song) busy_frames = loop ? 0x7fffffff : 120;
}
void music_play(int id, int loop) { (void)id; (void)loop; }
void music_stop(void)
{
    audio_lock();
    if (song) { tml_free(song); song = NULL; cursor = NULL; }
    audio_unlock();
    cur[0] = 0; busy_frames = 0;
}
void music_frame(void) { if (busy_frames > 0 && busy_frames != 0x7fffffff) busy_frames--; }
int music_busy(void) { return busy_frames > 0; }
void music_remember(void) { snprintf(saved, sizeof saved, "%s", cur); }
void music_restore(void) { if (saved[0]) music_play_name(saved, 1); else music_stop(); }

/* Akuji port: platform interface (device: src/sf3500 backend; host: scripted test harness) */
#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdint.h>
enum { PK_LEFT = 1, PK_RIGHT = 2, PK_UP = 4, PK_DOWN = 8, PK_JUMP = 16, PK_FIRE = 32, PK_PAUSE = 64, PK_KEY4 = 128,
       PK_ESC = 256, PK_TITLE = 512, PK_L1 = 1024, PK_R1 = 2048 };   /* TITLE = SELECT; L1/R1 raw (debug menu code) */
/* button assignment (flow.c, saved in settings.txt): which pad button jumps / fires; index into A B X Y L R */
#define BTN_N 6
extern int G_btn_jump, G_btn_fire;
extern const char *const BTN_NAMES[BTN_N];
void     plat_init(void);
void     plat_present(const uint16_t *fb);        /* 320x240 RGB565 */
uint32_t plat_keys(void);
void     plat_wait_frame(void);                   /* paces the loop to 60 Hz */
int      plat_quit_requested(void);
void     plat_shutdown(void);

/* audio (audio.c): sound effects by id, music by id; volume 0..100 */
void audio_init(const char *gamedir);
void audio_shutdown(void);
void sound_play(int id);
void music_play(int id, int loop);
void music_stop(void);
void audio_set_volume(int se_percent);
#endif

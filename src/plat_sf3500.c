/* Akuji port: SF3500 platform backend (display through the vendor driver, gamepad through cubevol's shared key word) */
#include "platform.h"
#include "sf3500/hwdisp.h"
#include "sf3500/joykey.h"
#include "sf3500/hwaudio.h"
#include <stdlib.h>
#include <time.h>

static int quit;
static struct timespec next;

void plat_init(void)
{
    joykey_init();
    hwdisp_init();
    hwdisp_set_target_aspect(4, 3);
    clock_gettime(CLOCK_MONOTONIC, &next);
}
void plat_present(const uint16_t *fb) { hwdisp_present(fb, 320, 240, 320 * 2); }
uint32_t plat_keys(void)
{
    unsigned k = joykey_read(); uint32_t r = 0;
    if ((k & (1u << JK_SELECT)) && (k & (1u << JK_START))) quit = 1;       /* hard exit, same as the other ports */
    if (k & (1u << JK_LEFT))  r |= PK_LEFT;
    if (k & (1u << JK_RIGHT)) r |= PK_RIGHT;
    if (k & (1u << JK_UP))    r |= PK_UP;
    if (k & (1u << JK_DOWN))  r |= PK_DOWN;
    {   static const int bj[BTN_N] = {JK_A, JK_B, JK_X, JK_Y, JK_L1, JK_R1};
        if (k & (1u << bj[G_btn_jump])) r |= PK_JUMP;
        if (k & (1u << bj[G_btn_fire])) r |= PK_FIRE; }
    if (k & (1u << JK_START)) r |= PK_PAUSE;
    if (k & (1u << JK_SELECT)) r |= PK_TITLE;
    if (k & (1u << JK_L1)) r |= PK_L1;
    if (k & (1u << JK_R1)) r |= PK_R1;
    return r;
}
void plat_wait_frame(void)
{
    next.tv_nsec += 16666667L;
    if (next.tv_nsec >= 1000000000L) { next.tv_nsec -= 1000000000L; next.tv_sec++; }
    struct timespec now; clock_gettime(CLOCK_MONOTONIC, &now);
    long long behind = (long long)(now.tv_sec - next.tv_sec) * 1000000000LL + (now.tv_nsec - next.tv_nsec);
    if (behind > 2 * 16666667LL) { next = now; return; }            /* more than two frames late: drop the backlog */
    if (behind > 0) return;                                        /* a little late: run the next frame at once, so the average stays 60 Hz */
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
}
int  plat_quit_requested(void) { return quit; }
void plat_shutdown(void) { hwaudio_deinit(); hwdisp_deinit(); }

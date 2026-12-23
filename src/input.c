/* Akuji port: input state block, updated like the original frame function does (0x46cc58) */
#include "game.h"
#include "platform.h"

extern uint8_t INP[0x40];
#define IN32(off) (*(int32_t *)(INP + (off)))
static uint32_t held;

/* start of frame: direction, key states, "any new press" flag */
void input_begin(uint32_t keys)
{
    held = keys;
    int dx = ((keys & PK_RIGHT) ? 1 : 0) - ((keys & PK_LEFT) ? 1 : 0);
    int dy = ((keys & PK_DOWN) ? 1 : 0) - ((keys & PK_UP) ? 1 : 0);
    IN32(0) = dx; IN32(4) = dy;
    INP[0x1c] = !!(keys & PK_JUMP); INP[0x1d] = !!(keys & PK_FIRE); INP[0x1e] = !!(keys & PK_PAUSE); INP[0x1f] = !!(keys & PK_KEY4);
    INP[0x34] = 0;
    if ((INP[0x1c] == 1 && INP[0x20] == 0) || (INP[0x1d] == 1 && INP[0x21] == 0) || (INP[0x1e] == 1 && INP[0x22] == 0)) INP[0x34] = 1;
}

/* end of frame */
void input_end(void)
{
    if (IN32(0) == 0 && IN32(4) == 0) { INP[0x10] = 0; IN32(0x14) = 0; }
    INP[0x11] = IN32(4) < 0;
    if (IN32(0) != 0 || IN32(4) != 0) INP[0x10] = 1;
    if (IN32(0x14) > 0) IN32(0x14)--;
    if (IN32(0x18) > 0) IN32(0x18)--;
    if (IN32(0x18) == 0) { IN32(8) = 0; IN32(0xc) = 0; }
    for (int i = 0; i < 4; i++) {
        if (INP[0x1c + i]) INP[0x20 + i] = 1; else { INP[0x20 + i] = 0; IN32(0x24 + i * 4) = 0; }
        if (IN32(0x24 + i * 4) > 0) IN32(0x24 + i * 4)--;
    }
}
int input_pressed_ok(void)     /* FUN_00466e4c: confirm button just pressed */
{
    return INP[0x1c] == 1 && INP[0x20] == 0;
}

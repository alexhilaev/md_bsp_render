#include "bsp.h"
#include <stdio.h>
#include <string.h>
static unsigned fills;
void draw_column_asm(uint8_t *dst, int16_t count, uint32_t color) {
    ++fills;
    memset(dst, color & 255, count);
}
int main(void) {
    memset(frame_buffer, 0x0d, sizeof(frame_buffer));
    Player p = player_start;
    render_bsp(&p);
#if !STAGE_DRAW_ENABLED
    if (fills) return 1;
    for (unsigned i = 0; i < sizeof(frame_buffer); ++i)
        if (frame_buffer[i] != 0x0d) return 2;
#elif !STAGE_PROJ_ENABLED
    for (int x = 0; x < SCREEN_W; ++x)
        for (int y = 0; y < SCREEN_H; ++y)
#if VIEW_DISTANCE > 0
            if (frame_buffer[x * SCREEN_H + y] != 0) return 4;
#else
            if (frame_buffer[x * SCREEN_H + y] != FB_PIXEL(y < HALF_H ? 1 : 2)) return 4;
#endif
#else
    unsigned changed = 0;
    for (unsigned i = 0; i < sizeof(frame_buffer); ++i)
        changed += frame_buffer[i] != 0x0d;
    if (!changed) return 5;
#endif
    puts("Renderer work bypass PASS");
    return 0;
}

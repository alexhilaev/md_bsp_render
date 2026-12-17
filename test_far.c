#include "bsp.h"
#include <stdio.h>
#include <string.h>
extern uint16_t bsp_test_leaves, bsp_test_projected, bsp_test_rejected;
#ifdef HOST_TEST
void draw_column_asm(uint8_t *dst, int16_t count, uint32_t color) {
    memset(dst, color & 255, count);
}
#endif
int main(void) {
    Player p = player_start;
    p.angle = 0;
    render_bsp(&p);
    if (!bsp_test_leaves || !bsp_test_projected) return 1;
    /* Entire fixture is ahead of the camera but past the far plane. */
    p.x = -2048L * 65536L;
    render_bsp(&p);
    if (bsp_test_leaves || bsp_test_projected || bsp_test_rejected != 1) return 2;
    for (int x = 0; x < SCREEN_W; ++x)
        for (int y = 0; y < SCREEN_H; ++y)
            if (frame_buffer[x * SCREEN_H + y] != FB_PIXEL(y < HALF_H ? 1 : 2)) return 3;
    puts("Far plane: near geometry retained, distant root rejected before segment projection PASS");
    return 0;
}

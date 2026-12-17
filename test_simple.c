#include "bsp.h"
#include <stdio.h>
#include <string.h>
extern uint16_t bsp_test_leaves, bsp_test_projected;
#ifdef HOST_TEST
void draw_column_asm(uint8_t *dst, int16_t count, uint32_t color) {
    if (count <= 0 || count > SCREEN_H || dst < frame_buffer ||
        dst + count > frame_buffer + sizeof(frame_buffer)) __builtin_trap();
    memset(dst, color & 255, count);
}
#endif
int main(void) {
    if (level_sector_at(0,0) != 0 || level_sector_at(48,0) != 0 ||
        level_sector_at(112,0) != 1 || level_sector_at(159,15) != 1 ||
        level_sector_at(112,32) != NO_SECTOR ||
        level_sector_at(-65,0) != NO_SECTOR ||
        level_sector_at(161,0) != NO_SECTOR) return 1;
    Player p = player_start;
    render_bsp(&p);
    if (bsp_test_leaves != 2 || !bsp_test_projected ||
        frame_buffer[HALF_W * SCREEN_H + HALF_H] != FB_PIXEL(5)) return 2;
    for (int a = 0; a < 1024; a += 8) {
        p.angle = a;
        render_bsp(&p);
        for (unsigned i = 0; i < sizeof(frame_buffer); ++i) {
            if ((frame_buffer[i] & 15) > 5) return 3;
        }
    }
    puts("Square room/corridor: containment, BSP portal, far wall and angle sweep PASS");
    return 0;
}

#include "bsp.h"
#include <stdio.h>
#include <string.h>
const uint16_t vertex_count = 2, seg_count = 7, sector_count = 7;
const Vertex vertices[] = {{600,-64},{600,64}};
const Sector sectors[] = {
    {0,96,0x02020202,0x01010101},
    {8,80,0,0}, /* upper 16 and lower 8 */
    {16,80,0,0}, /* both 16 */
    {17,79,0,0}, /* both 17: preserve */
    {-8,104,0,0}, /* no front-facing bands */
    {48,48,0,0}, /* closed */
    {8,79,0,0} /* preserve upper, omit lower */
};
const Seg segs[] = {
    {0,1,0,1,0x03030303}, {0,1,0,2,0x03030303},
    {0,1,0,3,0x03030303}, {0,1,0,4,0x03030303},
    {0,1,0,5,0x03030303}, {0,1,0,NO_SECTOR,0x03030303},
    {0,1,0,6,0x03030303}
};
const uint16_t node_count = 0, subsector_count = 0;
const BSPNode bsp_nodes[] = {{0}};
const Subsector subsectors[] = {{0}};
const Player player_start = {0,0,48L*65536L,0};
extern uint16_t test_portal_lod(uint16_t index, int32_t az, int32_t bz,
                                int steps, int16_t *top, int16_t *bottom);
void draw_column_asm(uint8_t *dst, int16_t count, uint32_t color) {
    while (count-- > 0) *dst++ = (uint8_t)color;
}
int main(void) {
    const uint16_t flags[] = {3,3,0,0,0,0,2};
    const int32_t depths[][2] = {{512,512},{513,512},{512,513},{513,513},{600,600}};
    for (unsigned i = 0; i < seg_count; ++i)
        for (unsigned d = 0; d < sizeof(depths)/sizeof(depths[0]); ++d)
            for (int steps = 0; steps < 2; ++steps) {
                int16_t top = 0, bottom = SCREEN_H;
                memset(frame_buffer, 0xee, sizeof(frame_buffer));
                unsigned expected = DISTANT_PORTAL_LOD_ENABLED && d >= 3 ? flags[i] : 0;
                unsigned actual = test_portal_lod(i, depths[d][0], depths[d][1], steps, &top, &bottom);
                if (actual != expected) return 1;
                /* Closed portals and solid walls stay closed. */
                if ((i == 4 || i == 5) && top != bottom) return 2;
                /* Both omitted: opening reaches the front plane boundaries
                 * and contains no wall fills or black outlines. */
                if (expected == 3) {
                    if (top >= bottom) return 3;
                    for (int y = top; y < bottom; ++y)
                        if (frame_buffer[y] != 0xee) return 4;
                    for (int y = 0; y < top; ++y)
                        if (frame_buffer[y] != FB_PIXEL(1)) return 5;
                    for (int y = bottom; y < SCREEN_H; ++y)
                        if (frame_buffer[y] != FB_PIXEL(2)) return 6;
                }
            }
    puts("Portal LOD: distance/height boundaries, closed/solid guards, planes and outlines PASS");
    return 0;
}

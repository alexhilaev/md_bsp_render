/* Original projection-only fixtures: camera looks along +X. */
#include "bsp.h"
#include <stdio.h>

const uint16_t vertex_count = 10, seg_count = 5, sector_count = 1;
const Vertex vertices[] = {
    {384, -10}, {384, 0}, /* width 1 at threshold: keep */
    {385, -10}, {385, 0}, /* width 1 beyond threshold: drop */
    {385, -20}, {385, 0}, /* width 2 beyond threshold: keep */
    {384, -10}, {385, 0}, /* only one endpoint beyond: keep */
    {385, 380}, {385, 760} /* wide wall clipped to one column: keep */
};
const Seg segs[] = {
    {0,1,0,NO_SECTOR,0}, {2,3,0,NO_SECTOR,0},
    {4,5,0,NO_SECTOR,0}, {6,7,0,NO_SECTOR,0}, {8,9,0,NO_SECTOR,0}
};
const Sector sectors[] = {{0,96,0,0}};
const uint16_t node_count = 0, subsector_count = 0;
const BSPNode bsp_nodes[] = {{0}};
const Subsector subsectors[] = {{0}};
const Player player_start = {0,0,0,0};
extern int test_project_seg(uint16_t index, const Player *p);
void draw_column_asm(uint8_t *dst, int16_t count, uint32_t color) {
    while (count-- > 0) *dst++ = (uint8_t)color;
}
int main(void) {
    for (uint16_t i = 0; i < seg_count; ++i) {
        int expected = !(DISTANT_THIN_SEG_CULL_ENABLED && i == 1);
        if (test_project_seg(i, &player_start) != expected) {
            fprintf(stderr, "Thin-segment fixture %u failed\n", i);
            return 1;
        }
    }
    puts("Thin-segment LOD: distance, width, mixed endpoints and screen clipping PASS");
    return 0;
}

/* Original minimal performance map: one 128x128 square room and a
 * 96x32 eastbound corridor, closed at its far end. Left-front winding.
 * Room: x=-64..64, y=-64..64. Corridor: x=64..160, y=-16..16.
 * The engine's map-center spawn is (48,0), inside the room facing east.
 * Entire forward corridor fits the current 128-unit view distance.
 * Eight vertices, ten segs, two convex leaves, one BSP partition. */
#include "bsp.h"

const uint16_t vertex_count = 8, sector_count = 2, seg_count = 10;
const Vertex vertices[] = {
    {-64,-64}, {64,-64}, {64,-16}, {160,-16},
    {160,16}, {64,16}, {64,64}, {-64,64}
};
const Sector sectors[] = {
    {0,96,0x02020202,0x01010101},
    {0,96,0x02020202,0x01010101}
};
const Seg segs[] = {
    /* Room, including its open doorway into the corridor. */
    {0,1,0,NO_SECTOR,0x03030303},
    {1,2,0,NO_SECTOR,0x03030303},
    {2,5,0,1,        0x03030303},
    {5,6,0,NO_SECTOR,0x03030303},
    {6,7,0,NO_SECTOR,0x03030303},
    {7,0,0,NO_SECTOR,0x03030303},
    /* Corridor, with the reverse portal back into the room. */
    {2,3,1,NO_SECTOR,0x05050505},
    {3,4,1,NO_SECTOR,0x05050505},
    {4,5,1,NO_SECTOR,0x05050505},
    {5,2,1,0,        0x03030303}
};
const uint16_t subsector_count = 2, node_count = 1;
const Subsector subsectors[] = {{0,6},{6,4}};
const BSPNode bsp_nodes[] = {{64,0,0,128,0x8001,0x8000}};
const Player player_start = {48L*65536L,0,48L*65536L,0};

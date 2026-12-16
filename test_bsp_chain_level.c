/* Four original, solid rooms in an intentionally non-topological BSP chain:
 * node 0 refers forward to node 1; the root is node 2. */
#include "bsp.h"
const uint16_t vertex_count = 10, sector_count = 4, seg_count = 16;
const Vertex vertices[] = {
    {-256,-128}, {-256,128}, {-128,-128}, {-128,128},
    {0,-128}, {0,128}, {128,-128}, {128,128}, {256,-128}, {256,128}
};
const Sector sectors[] = {
    {0,128,0x02020202,0x01010101}, {16,112,0x04040404,0x05050505},
    {32,96,0x05050505,0x04040404}, {0,128,0x02020202,0x01010101}
};
#define ROOM(a,b,c,d,s,color) \
    {a,b,s,NO_SECTOR,color}, {b,c,s,NO_SECTOR,color}, \
    {c,d,s,NO_SECTOR,color}, {d,a,s,NO_SECTOR,color}
const Seg segs[] = {
    ROOM(0,2,3,1,0,0x03030303), ROOM(2,4,5,3,1,0x06060606),
    ROOM(4,6,7,5,2,0x07070707), ROOM(6,8,9,7,3,0x03030303)
};
const uint16_t subsector_count = 4, node_count = 3;
const Subsector subsectors[] = {{0,4}, {4,4}, {8,4}, {12,4}};
const BSPNode bsp_nodes[] = {
    {0,0,0,256,1,0x8001}, {128,0,0,256,0x8003,0x8002},
    {-128,0,0,256,0,0x8000}
};
const Player player_start = {-192L * 65536L,0,48L * 65536L,0};

/* Original two-room BSP fixture, unrelated to any commercial level. */
#include "bsp.h"
const uint16_t vertex_count = 6, sector_count = 2, seg_count = 8;
const Vertex vertices[] = {
    {-256, -128}, {0, -128}, {0, 128}, {-256, 128},
    {256, -128}, {256, 128}
};
const Sector sectors[] = {
    {0, 128, 0x02020202, 0x01010101},
    {32, 96, 0x05050505, 0x04040404}
};
#ifdef BSP_TEST_SOLID
#define OTHER_LEFT NO_SECTOR
#define OTHER_RIGHT NO_SECTOR
#else
#define OTHER_LEFT 1
#define OTHER_RIGHT 0
#endif
#ifdef BSP_TEST_RIGHT
#define EDGE(a,b,s,t,c) {b,a,s,t,c}
#else
#define EDGE(a,b,s,t,c) {a,b,s,t,c}
#endif
const Seg segs[] = {
    EDGE(0, 1, 0, NO_SECTOR, 0x03030303),
    EDGE(1, 2, 0, OTHER_LEFT, 0x06060606),
    EDGE(2, 3, 0, NO_SECTOR, 0x03030303),
    EDGE(3, 0, 0, NO_SECTOR, 0x03030303),
    EDGE(1, 4, 1, NO_SECTOR, 0x07070707),
    EDGE(4, 5, 1, NO_SECTOR, 0x07070707),
    EDGE(5, 2, 1, NO_SECTOR, 0x07070707),
    EDGE(2, 1, 1, OTHER_RIGHT, 0x06060606)
};
const uint16_t subsector_count = 2, node_count = 1;
const Subsector subsectors[] = {{0, 4}, {4, 4}};
const BSPNode bsp_nodes[] = {{0, 0, 0, 256, 0x8001, 0x8000}};
const Player player_start = {-128L * 65536L, 0, 48L * 65536L, 0};

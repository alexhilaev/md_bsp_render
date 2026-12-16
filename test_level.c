/* Original regression room with a raised, low-ceiling central chamber. */
#include "bsp.h"
const uint16_t vertex_count = 12, sector_count = 2, seg_count = 16;
const Vertex vertices[] = {
    { -128, -256 },
    { 128, -256 },
    { 256, -128 },
    { 256, 128 },
    { 128, 256 },
    { -128, 256 },
    { -256, 128 },
    { -256, -128 },
    { -64, -64 },
    { -64, 64 },
    { 64, 64 },
    { 64, -64 },
};
const Sector sectors[] = {
    { 0, 128, 0x02020202, 0x01010101 },
    { 32, 96, 0x05050505, 0x04040404 }
};
const Seg segs[] = {
    { 0, 1, 0, NO_SECTOR, 0x03030303 },
    { 1, 2, 0, NO_SECTOR, 0x03030303 },
    { 2, 3, 0, NO_SECTOR, 0x03030303 },
    { 3, 4, 0, NO_SECTOR, 0x03030303 },
    { 4, 5, 0, NO_SECTOR, 0x03030303 },
    { 5, 6, 0, NO_SECTOR, 0x03030303 },
    { 6, 7, 0, NO_SECTOR, 0x03030303 },
    { 7, 0, 0, NO_SECTOR, 0x03030303 },
    { 8, 9, 0, 1, 0x06060606 },
    { 9, 10, 0, 1, 0x06060606 },
    { 10, 11, 0, 1, 0x06060606 },
    { 11, 8, 0, 1, 0x06060606 },
    { 9, 8, 1, 0, 0x06060606 },
    { 10, 9, 1, 0, 0x06060606 },
    { 11, 10, 1, 0, 0x06060606 },
    { 8, 11, 1, 0, 0x06060606 },
};
const uint16_t subsector_count = 0, node_count = 0;
const Subsector subsectors[] = {{0, 0}};
const BSPNode bsp_nodes[] = {{0, 0, 0, 0, 0, 0}};
const Player player_start = {0, -180L * 65536L, 48L * 65536L, 256};

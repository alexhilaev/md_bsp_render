#ifndef BSP_H
#define BSP_H

#include <stdint.h>

#include "render_config.h"
#define HALF_W   (SCREEN_W / 2)
#define HALF_H   (SCREEN_H / 2)
#define FOCAL_LEN_X HALF_W
/* Horizontal pixels become twice as wide on screen. Compensate vertically. */
#define FOCAL_LEN_Y (FOCAL_LEN_X * DISPLAY_SCALE_X)

/* Column-major [X][Y]: palette index in low nibble; mode 3 duplicates
 * it into the high nibble so conversion can copy packed pixel pairs. */
extern uint8_t frame_buffer[SCREEN_W * SCREEN_H];

// Ассемблерная функция заливки столбца (draw_col.s)
extern void draw_column_asm(uint8_t *dst, int16_t count, uint32_t color_long);

// Ассемблерный конвертер столбцов в 4bpp тайлы VDP (draw_col.s)
extern void convert_fb_to_tiles_asm(const uint8_t *fb, uint32_t *tile_buf);

typedef struct {
    int16_t x, y;
} Vertex;

#define NO_SECTOR 0xFFFF
#define MAX_RENDER_SEGS 1024
/* Non-palette sentinel: only a ceiling explicitly tagged as sky uses blue. */
#define SKY_COLOR 0x80808080UL

typedef struct {
    int16_t floor_h, ceil_h;
    uint32_t floor_color, ceil_color;
} Sector;

typedef struct {
    uint16_t v1, v2;
    uint16_t front_sector, back_sector;
    uint32_t wall_color;
} Seg;

typedef struct {
    uint16_t first_seg;
    uint16_t num_segs;
} Subsector;

typedef struct {
    int16_t x, y;
    int16_t dx, dy;
    uint16_t right_child;
    uint16_t left_child;
} BSPNode;

typedef struct {
    int32_t x, y, z;
    int16_t angle;
} Player;

extern const Vertex vertices[];
extern const Seg segs[];
extern const uint16_t vertex_count, seg_count;
extern const Sector sectors[];
extern const uint16_t sector_count;
extern const Subsector subsectors[];
extern const BSPNode bsp_nodes[];
extern const uint16_t subsector_count, node_count;
extern const Player player_start;

uint16_t level_sector_at(int16_t x, int16_t y);

void render_bsp(const Player *p);
void draw_minimap(const Player *p);

#endif

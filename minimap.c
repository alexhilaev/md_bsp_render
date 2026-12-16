#include "bsp.h"
#include "hud.h"

extern const int16_t sin_table[1024], cos_table[1024];

/* Native-resolution 64x64 north-up map, outside the 3D viewport.
 * White outlines = solid walls; red diamond + ray = player and heading.
 * Shape, not hue, distinguishes the player from the map geometry. */
#define MAP_X 0
#define MAP_Y 0
#define MAP_W HUD_MAP_W
#define MAP_H HUD_MAP_H
#define MAP_PAD 3
#define MAP_SPAN (MAP_H - MAP_PAD * 2 - 1)

static int32_t map_min_x, map_max_y, map_scale;
static int16_t map_offset_x, map_offset_y;
static uint32_t map_background[HUD_MAP_TILES * 8];
static uint8_t map_ready;

static void map_init(void) {
    int32_t min_x = vertices[0].x, max_x = min_x;
    int32_t min_y = vertices[0].y, max_y = min_y;
    for (uint16_t i = 1; i < vertex_count; ++i) {
        if (vertices[i].x < min_x) min_x = vertices[i].x;
        if (vertices[i].x > max_x) max_x = vertices[i].x;
        if (vertices[i].y < min_y) min_y = vertices[i].y;
        if (vertices[i].y > max_y) max_y = vertices[i].y;
    }
    int32_t width = max_x - min_x, height = max_y - min_y;
    map_scale = width > height ? width : height;
    if (!map_scale) map_scale = 1;
    map_min_x = min_x;
    map_max_y = max_y;
    map_offset_x = MAP_X + MAP_PAD + (MAP_SPAN - width * MAP_SPAN / map_scale) / 2;
    map_offset_y = MAP_Y + MAP_PAD + (MAP_SPAN - height * MAP_SPAN / map_scale) / 2;
}

static int16_t map_x(int32_t x) {
    return map_offset_x + (x - map_min_x) * MAP_SPAN / map_scale;
}

static int16_t map_y(int32_t y) {
    return map_offset_y + (map_max_y - y) * MAP_SPAN / map_scale;
}

static void map_pixel(int16_t x, int16_t y, uint8_t color) {
    if (x > MAP_X && x < MAP_X + MAP_W - 1 &&
        y > MAP_Y && y < MAP_Y + MAP_H - 1)
        hud_map_pixel(x, y, color);
}

static void map_line(int16_t x, int16_t y, int16_t end_x, int16_t end_y, uint8_t color) {
    int16_t dx = end_x > x ? end_x - x : x - end_x;
    int16_t dy = end_y > y ? y - end_y : end_y - y;
    int16_t sx = x < end_x ? 1 : -1, sy = y < end_y ? 1 : -1;
    int16_t err = dx + dy;
    for (;;) {
        map_pixel(x, y, color);
        if (x == end_x && y == end_y) break;
        int16_t twice = err * 2;
        if (twice >= dy) { err += dy; x += sx; }
        if (twice <= dx) { err += dx; y += sy; }
    }
}

void draw_minimap(const Player *p) {
    if (!vertex_count) return;
    if (!map_ready) {
        map_init();
        hud_clear_map();
        for (int16_t i = 0; i < MAP_W; ++i) {
            hud_map_pixel(i, 0, 4);
            hud_map_pixel(i, MAP_H - 1, 4);
            hud_map_pixel(0, i, 4);
            hud_map_pixel(MAP_W - 1, i, 4);
        }
        for (uint16_t i = 0; i < seg_count; ++i) {
            const Vertex *a = &vertices[segs[i].v1], *b = &vertices[segs[i].v2];
            map_line(map_x(a->x), map_y(a->y), map_x(b->x), map_y(b->y), 7);
        }

        for (int16_t i = 0; i < HUD_MAP_TILES * 8; ++i)
            map_background[i] = hud_tiles[i];
        map_ready = 1;
    }
    /* Restore the cached static geometry; only the marker is redrawn. */
    for (int16_t i = 0; i < HUD_MAP_TILES * 8; ++i)
        hud_tiles[i] = map_background[i];

    int16_t x = map_x(p->x >> 16), y = map_y(p->y >> 16);
    /* Keep the marker visible at the edge when walking outside the level. */
    if (x < MAP_X + 3) x = MAP_X + 3;
    if (x > MAP_X + MAP_W - 4) x = MAP_X + MAP_W - 4;
    if (y < MAP_Y + 3) y = MAP_Y + 3;
    if (y > MAP_Y + MAP_H - 4) y = MAP_Y + MAP_H - 4;
    int16_t angle = p->angle & 1023;
    int16_t dx = ((int32_t)cos_table[angle] * 5) / 16384;
    int16_t dy = -((int32_t)sin_table[angle] * 5) / 16384;
    /* Dark halo separates the marker from a coincident wall. */
    for (int16_t ox = -2; ox <= 2; ++ox)
        for (int16_t oy = -2; oy <= 2; ++oy)
            map_pixel(x + ox, y + oy, 0);
    map_line(x, y, x + dx, y + dy, 8);
    map_line(x, y - 2, x + 1, y, 8);
    map_line(x + 1, y, x, y + 2, 8);
    map_line(x, y + 2, x - 1, y, 8);
    map_line(x - 1, y, x, y - 2, 8);
    map_pixel(x, y, 8);
}

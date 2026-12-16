#include "hud.h"

uint32_t hud_tiles[HUD_TILE_BYTES / 4];

void hud_clear_map(void) {
    for (int16_t i = 0; i < HUD_MAP_TILES * 8; ++i) hud_tiles[i] = 0;
}

void hud_clear_counter(void) {
    for (int16_t i = HUD_MAP_TILES * 8; i < HUD_TILE_COUNT * 8; ++i) hud_tiles[i] = 0;
}

static void tile_pixel(int16_t x, int16_t y, uint8_t color, int16_t columns, int16_t offset) {
    uint8_t *bytes = (uint8_t *)hud_tiles;
    int16_t index = offset + ((y / 8) * columns + x / 8) * 32 + (y & 7) * 4 + (x & 7) / 2;
    int16_t shift = (x & 1) ? 0 : 4;
    bytes[index] = (bytes[index] & ~(15 << shift)) | ((color & 15) << shift);
}

void hud_map_pixel(int16_t x, int16_t y, uint8_t color) {
    if (x >= 0 && x < HUD_MAP_W && y >= 0 && y < HUD_MAP_H)
        tile_pixel(x, y, color, HUD_MAP_COLS, 0);
}

void hud_counter_pixel(int16_t x, int16_t y, uint8_t color) {
    if (x >= 0 && x < HUD_COUNTER_W && y >= 0 && y < HUD_COUNTER_H)
        tile_pixel(x, y, color, 2, HUD_MAP_TILES * 32);
}

static void vram_write(uint16_t address) {
    *(volatile uint32_t *)0xC00004 = 0x40000000UL |
        ((uint32_t)(address & 0x3FFF) << 16) | (address >> 14);
}

void hud_upload(void) {
    vram_write(HUD_VRAM);
    const uint8_t *bytes = (const uint8_t *)hud_tiles;
    for (int16_t i = 0; i < HUD_TILE_BYTES; i += 2)
        *(volatile uint16_t *)0xC00000 = ((uint16_t)bytes[i] << 8) | bytes[i + 1];
}

void hud_init(void) {
    hud_clear_map();
    hud_clear_counter();
    hud_upload();
    /* Both Plane A banks share the same HUD tiles outside the viewport.
     * Map: (8,8)..(71,71); counter: (296,8)..(311,15). */
    for (int16_t bank = 0; bank < 2; ++bank) {
        uint16_t base = 0xC000 + bank * 0x1000;
        for (int16_t row = 0; row < HUD_MAP_ROWS; ++row) {
            vram_write(base + ((row + 1) * 64 + 1) * 2);
            for (int16_t col = 0; col < HUD_MAP_COLS; ++col)
                *(volatile uint16_t *)0xC00000 = HUD_VRAM / 32 + row * HUD_MAP_COLS + col;
        }
        vram_write(base + (64 + 37) * 2);
        *(volatile uint16_t *)0xC00000 = HUD_VRAM / 32 + HUD_MAP_TILES;
        *(volatile uint16_t *)0xC00000 = HUD_VRAM / 32 + HUD_MAP_TILES + 1;
    }
}

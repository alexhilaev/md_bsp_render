#ifndef HUD_H
#define HUD_H

#include <stdint.h>
#include "render_config.h"

#define HUD_MAP_W 64
#define HUD_MAP_H 64
#define HUD_MAP_COLS (HUD_MAP_W / 8)
#define HUD_MAP_ROWS (HUD_MAP_H / 8)
#define HUD_MAP_TILES (HUD_MAP_COLS * HUD_MAP_ROWS)
#define HUD_COUNTER_W 16
#define HUD_COUNTER_H 8
#define HUD_TILE_COUNT (HUD_MAP_TILES + 2)
#define HUD_TILE_BYTES (HUD_TILE_COUNT * 32)
#define HUD_VRAM (VRAM_BANK1 + TILE_BYTES)

/* Packed native-resolution tiles, independent of the doubled 3D framebuffer. */
extern uint32_t hud_tiles[HUD_TILE_BYTES / 4];
void hud_clear_map(void);
void hud_clear_counter(void);
void hud_map_pixel(int16_t x, int16_t y, uint8_t color);
void hud_counter_pixel(int16_t x, int16_t y, uint8_t color);
void hud_init(void);
/* Call immediately after vdp_dma_tiles presents at VBlank. */
void hud_upload(void);

#endif

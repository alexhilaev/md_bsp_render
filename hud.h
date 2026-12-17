#ifndef HUD_H
#define HUD_H

#include <stdint.h>
#include "render_config.h"
#include "raster_profile.h"

#define HUD_MAP_W 64
#define HUD_MAP_H 64
#define HUD_MAP_COLS (HUD_MAP_W / 8)
#define HUD_MAP_ROWS (HUD_MAP_H / 8)
#define HUD_MAP_TILES (HUD_MAP_COLS * HUD_MAP_ROWS)
#define HUD_COUNTER_W 32
#define HUD_COUNTER_H 8
#define HUD_COUNTER_TILES (HUD_COUNTER_W / 8)
#define HUD_TILE_COUNT (HUD_MAP_TILES + HUD_COUNTER_TILES)
#define HUD_TILE_BYTES (HUD_TILE_COUNT * 32)
#define HUD_VRAM (VRAM_BANK1 + TILE_BYTES)

/* Packed native-resolution tiles, independent of the doubled 3D framebuffer. */
extern uint32_t hud_tiles[HUD_TILE_BYTES / 4];
void hud_clear_map(void);
void hud_clear_counter(void);
void hud_map_pixel(int16_t x, int16_t y, uint8_t color);
void hud_counter_pixel(int16_t x, int16_t y, uint8_t color);
void hud_init(void);
#define HUD_PROFILE_W 40
#define HUD_PROFILE_H (PROFILE_STAGES * 8)
#define HUD_PROFILE_BYTES (HUD_PROFILE_W * HUD_PROFILE_H / 2)
uint16_t hud_mini_glyph(char c);
void hud_profile_chart(const uint16_t percent[PROFILE_STAGES]);
/* Call immediately after vdp_dma_tiles presents at VBlank. */
void hud_upload(void);

#endif

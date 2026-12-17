#include "bsp.h"
#include "fps.h"
#include "hud.h"
#include "raster_profile.h"

extern volatile uint32_t vblank_counter;

extern void vdp_init(void);
extern void vdp_vsync(void);
extern void vdp_load_palette(const uint16_t *pal_16);
extern void vdp_setup_tilemap(void);
extern void vdp_dma_tiles(const uint32_t *src, uint16_t num_bytes);
extern uint8_t read_joypad(void);

extern const int16_t sin_table[1024];
extern const int16_t cos_table[1024];

static uint32_t vdp_tile_buffer[TILE_COUNT * 8];

static const uint16_t palette[16] = {
    0x0000,
    0x0222, /* 1: charcoal ceiling */
    0x0244, /* 2: dark brown floor */
    0x0888, /* 3: gray stone */
    0x0444, /* 4: dark concrete */
    0x0666, /* 5: muted olive/brown */
    0x0777, /* 6: warm gray/tan */
    0x0EEE, /* 7: white HUD outlines */
    0x000E, /* 8: red minimap cursor, never a surface color */
    0x0ECA, /* 9: light blue sky only */
    0x0444, 0x0666, 0x0888, 0x0244, 0x0466, 0x0688
};

#define BTN_UP    0x01
#define BTN_DOWN  0x02
#define BTN_LEFT  0x04
#define BTN_RIGHT 0x08
#define BTN_B     0x10
#define BTN_C     0x20
#define BTN_A     0x40
#define BTN_START 0x80

int main(void) {
    vdp_init();
    vdp_load_palette(palette);
    vdp_setup_tilemap();
#if HUD_ENABLED
    hud_init();
#endif


    Player player = player_start;
    player.angle &= 1023;
    /* Start at the map bounds' center, independent of imported spawn units. */
    if (vertex_count) {
        int32_t min_x = vertices[0].x, max_x = min_x;
        int32_t min_y = vertices[0].y, max_y = min_y;
        for (uint16_t i = 1; i < vertex_count; ++i) {
            if (vertices[i].x < min_x) min_x = vertices[i].x;
            if (vertices[i].x > max_x) max_x = vertices[i].x;
            if (vertices[i].y < min_y) min_y = vertices[i].y;
            if (vertices[i].y > max_y) max_y = vertices[i].y;
        }
        player.x = ((min_x + max_x) / 2) * 65536L;
        player.y = ((min_y + max_y) / 2) * 65536L;
    }
    player.z = 48L * 65536L;
    uint16_t spawn_sector = level_sector_at(player.x >> 16, player.y >> 16);
    if (spawn_sector != NO_SECTOR)
        player.z = ((int32_t)sectors[spawn_sector].floor_h + 48) * 65536L;

#if HUD_ENABLED
    FpsCounter fps;
    int16_t refresh_hz = (*(volatile uint8_t *)0xA10001 & 0x40) ? 50 : 60;
    fps_init(&fps, vblank_counter, refresh_hz);
    profile_init(refresh_hz);
#endif

    while (1) {
        raster_stage(RASTER_HUD);
#if STAGE_HUD_ENABLED
        uint8_t pad = read_joypad();

        if (pad & BTN_LEFT)  player.angle = (player.angle + 8) & 1023;
        if (pad & BTN_RIGHT) player.angle = (player.angle - 8) & 1023;

        int32_t dx = (int32_t)cos_table[player.angle] * 16;
        int32_t dy = (int32_t)sin_table[player.angle] * 16;

        if (pad & BTN_UP) {
            player.x += dx;
            player.y += dy;
        }
        if (pad & BTN_DOWN) {
            player.x -= dx;
            player.y -= dy;
        }

        if (pad & BTN_A) {
            player.x -= dy;
            player.y += dx;
        }
        if (pad & BTN_C) {
            player.x += dy;
            player.y -= dx;
        }

        /* Static sector floors determine eye height; movement remains noclip. */
        uint16_t sector = level_sector_at(player.x >> 16, player.y >> 16);
        if (sector != NO_SECTOR)
            player.z = ((int32_t)sectors[sector].floor_h + 48) * 65536L;

#endif
        render_bsp(&player);
        raster_stage(RASTER_HUD);
#if HUD_ENABLED && HUD_MINIMAP_ENABLED && STAGE_HUD_ENABLED
        draw_minimap(&player);
#endif
#if HUD_ENABLED
        draw_fps(&fps);
#endif
#if STAGE_CONV_ENABLED
        raster_stage(RASTER_CONVERT);
        convert_fb_to_tiles_asm(frame_buffer, vdp_tile_buffer);
#endif
#if STAGE_DMA_ENABLED
        raster_stage(RASTER_DMA);
        vdp_dma_tiles(vdp_tile_buffer, sizeof(vdp_tile_buffer));
#elif STAGE_WAIT_ENABLED
        raster_stage(RASTER_IDLE);
        vdp_vsync();
#endif
        raster_stage(RASTER_HUD);
#if HUD_ENABLED
        hud_upload();
        fps_record_frame(&fps, vblank_counter);
        profile_frame_end();
#endif
    }

    return 0;
}

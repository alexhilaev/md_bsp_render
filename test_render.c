#include "bsp.h"
#include "fps.h"
#include "hud.h"
#include <stdio.h>
#include <string.h>

#ifdef HOST_TEST
void draw_column_asm(uint8_t *dst, int16_t count, uint32_t color) {
    if (count > 0) {
        if (count > SCREEN_H || dst < frame_buffer ||
            dst + count > frame_buffer + sizeof(frame_buffer) ||
            (dst - frame_buffer) % SCREEN_H + count > SCREEN_H) {
            fputs("column write outside framebuffer\n", stderr);
            __builtin_trap();
        }
        memset(dst, color & 255, count);
    }
}
#endif

static uint8_t map_pixel_at(int x, int y) {
    const uint8_t *bytes = (const uint8_t *)hud_tiles;
    int index = ((y / 8) * HUD_MAP_COLS + x / 8) * 32 + (y & 7) * 4 + (x & 7) / 2;
    return (bytes[index] >> ((x & 1) ? 0 : 4)) & 15;
}

static int test_fps(void) {
    FpsCounter fps;
    fps_init(&fps, 0, 60);
    if (fps.ready) return 1;
    for (uint32_t i = 1; i <= 20; ++i) fps_record_frame(&fps, i * 3);
    if (!fps.ready || fps.value != 20) return 1;
    /* PAL, including an interval longer than exactly one second. */
    fps_init(&fps, 0, 50);
    for (uint32_t i = 1; i <= 13; ++i) fps_record_frame(&fps, i * 4);
    if (!fps.ready || fps.value != 13) return 1;
    fps_init(&fps, UINT32_MAX - 29, 60);
    for (uint32_t i = 1; i <= 60; ++i)
        fps_record_frame(&fps, UINT32_MAX - 29 + i);
    if (!fps.ready || fps.value != 60) return 1;
    memset(frame_buffer, 9, sizeof(frame_buffer));
    memset(hud_tiles, 0x99, sizeof(hud_tiles));
    draw_fps(&fps);
    const uint8_t *bytes = (const uint8_t *)hud_tiles;
    for (int i = 0; i < HUD_MAP_TILES * 32; ++i)
        if (bytes[i] != 0x99) return 1;
    int text_pixels = 0;
    for (int i = HUD_MAP_TILES * 32; i < HUD_TILE_BYTES; ++i)
        if ((bytes[i] >> 4) == 7 || (bytes[i] & 15) == 7) ++text_pixels;
    for (unsigned i = 0; i < sizeof(frame_buffer); ++i)
        if (frame_buffer[i] != 9) return 1;
    if (!text_pixels) return 1;
    puts("FPS timing (NTSC/PAL/wraparound) and overlay bounds: PASS");
    return 0;
}

static int test_sectors(void) {
    Player p = {0, -180L * 65536L, 48L * 65536L, 256};
    if (level_sector_at(0, -180) != 0 || level_sector_at(0, 0) != 1 ||
        level_sector_at(1000, 1000) != NO_SECTOR) {
        fprintf(stderr, "sectors: %u %u %u\n", level_sector_at(0, -180), level_sector_at(0, 0), level_sector_at(1000, 1000));
        return 1;
    }
    render_bsp(&p);
    /* Central window: upper lintel and lower sill hide geometry, but the
     * horizontal eye ray reaches the far room wall (not a solid pillar). */
    const uint8_t *col = frame_buffer + HALF_W * SCREEN_H;
    if (col[15] != FB_PIXEL(6) || col[56] != FB_PIXEL(3) || col[75] != FB_PIXEL(6)) {
        fprintf(stderr, "window pixels: %u %u %u (expected 6 3 6)\n",
                col[15], col[56], col[75]);
        return 1;
    }
    /* The far edge cannot overwrite the near sector ceiling/floor. */
    if (col[30] != FB_PIXEL(1) || col[64] != FB_PIXEL(5)) {
        fprintf(stderr, "plane pixels: %u %u\n", col[30], col[64]);
        return 1;
    }
    p.y = 0;
    p.z = 64L * 65536L;
    render_bsp(&p);
    col = frame_buffer + HALF_W * SCREEN_H;
    if (col[0] != FB_PIXEL(1) || col[SCREEN_H - 1] != FB_PIXEL(5)) {
        fprintf(stderr, "inside planes: %u %u\n", col[0], col[SCREEN_H - 1]);
        return 1;
    }
    /* Far solid wall: one black pixel at each boundary, with its interior
     * and the surrounding ceiling/floor left unchanged. */
    if (col[35] != FB_PIXEL(1) || col[36] != FB_PIXEL(0) || col[37] != FB_PIXEL(3) ||
        col[74] != FB_PIXEL(3) || col[75] != FB_PIXEL(0) || col[76] != FB_PIXEL(2)) {
        fprintf(stderr, "wall outline pixels: %u %u %u %u %u %u\n",
                col[35], col[36], col[37], col[74], col[75], col[76]);
        return 1;
    }
    puts("Sector containment, window bands, opening visibility, plane clipping and outlines: PASS");
    return 0;
}

int main(int argc, char **argv) {
    (void)argv;
    Player p = {0, -180L * 65536L, 48L * 65536L, 256};
    FpsCounter fps;
    fps_init(&fps, 0, 60);
    if (argc > 1) {
        if (test_fps() || test_sectors()) return 1;
        for (int y = -300; y <= 300; y += 60)
            for (int x = -300; x <= 300; x += 60)
                for (int a = 0; a < 1024; a += 8) {
                    p.x = x * 65536L;
                    p.y = y * 65536L;
                    p.angle = a;
                    render_bsp(&p);
                    draw_minimap(&p);
                }
        memset(frame_buffer, 9, sizeof(frame_buffer));
        memset(hud_tiles, 0x99, sizeof(hud_tiles));
        p.x = 0; p.y = -180L * 65536L; p.angle = 256;
        draw_minimap(&p);
        for (unsigned i = 0; i < sizeof(frame_buffer); ++i)
            if (frame_buffer[i] != 9) return 1;
        const uint8_t *bytes = (const uint8_t *)hud_tiles;
        for (int i = HUD_MAP_TILES * 32; i < HUD_TILE_BYTES; ++i)
            if (bytes[i] != 0x99) return 1;
        /* Original fixture spans -256..256; marker at (0,-180). */
        const int marker_x = 3 + 256 * (HUD_MAP_H - 7) / 512;
        const int marker_y = 3 + 436 * (HUD_MAP_H - 7) / 512;
        if (map_pixel_at(marker_x, marker_y - 5) != 8) return 1;
        p.angle = 0;
        draw_minimap(&p);
        if (map_pixel_at(marker_x + 5, marker_y) != 8 ||
            map_pixel_at(marker_x, marker_y - 5) != 0) return 1;
        puts("Renderer sweep (15488 poses), minimap bounds and heading: PASS");
        return 0;
    }
    for (int a = 0; a < 1024; a += 8) {
        p.angle = a;
        render_bsp(&p);
        draw_minimap(&p);
        draw_fps(&fps);
        fps_record_frame(&fps, (a / 8 + 1) * 3);
        fwrite(frame_buffer, 1, sizeof(frame_buffer), stdout);
        fwrite(hud_tiles, 1, sizeof(hud_tiles), stdout);
    }
    return 0;
}

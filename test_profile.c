#include "raster_profile.h"
#include "hud.h"
#include <stdio.h>
#include <string.h>

uint32_t profile_test_tick;
static uint32_t now;
uint32_t profile_test_clock(void) { return now; }
extern uint32_t hud_profile_tiles[HUD_PROFILE_BYTES / 4];

static unsigned pixel(unsigned x, unsigned y) {
    const unsigned char *p = (const unsigned char *)hud_profile_tiles;
    unsigned i = ((y / 8) * (HUD_PROFILE_W / 8) + x / 8) * 32 + (y & 7) * 4 + (x & 7) / 2;
    return (p[i] >> ((x & 1) ? 0 : 4)) & 15;
}
static int value_at(unsigned row, unsigned value) {
    char text[4] = {'0' + value / 100, '0' + value / 10 % 10,
                    '0' + value % 10, '%'};
    for (unsigned ch = 0; ch < 4; ++ch) {
        unsigned glyph = hud_mini_glyph(text[ch]);
        for (unsigned y = 0; y < 5; ++y)
            for (unsigned x = 0; x < 3; ++x)
                if (pixel(20 + ch * 4 + x, row * 8 + 1 + y) !=
                    ((glyph & (1U << (14 - y * 3 - x))) ? 7 : 0)) return 1;
    }
    return 0;
}
int main(void) {
    memset(hud_tiles, 0x99, sizeof(hud_tiles));
    uint16_t p[PROFILE_STAGES] = {0, 25, 50, 75, 100, 200, 50};
    hud_profile_chart(p);
    for (unsigned i = 0; i < PROFILE_STAGES; ++i)
        if (value_at(i, i < 5 ? i * 25 : i == 5 ? 100 : 50)) return 1;
    /* No bars, backgrounds or horizontal rules: only white minifont pixels.
     * Every row has a clear bottom margin and clear right margin. */
    for (unsigned y = 0; y < HUD_PROFILE_H; ++y)
        for (unsigned x = 0; x < HUD_PROFILE_W; ++x) {
            if (pixel(x,y) != 0 && pixel(x,y) != 7) return 8;
            if ((x >= 35 || y % 8 == 0 || y % 8 >= 6) && pixel(x,y)) return 9;
        }
    const unsigned char *bytes = (const unsigned char *)hud_tiles;
    for (unsigned i = 0; i < sizeof(hud_tiles); ++i)
        if (bytes[i] != 0x99) return 2;
    uint32_t old[HUD_PROFILE_BYTES / 4];
    memcpy(old, hud_profile_tiles, sizeof(old));
    profile_init(60);
    now = 10; profile_stage(RASTER_CULL);
    now = 30; profile_stage(RASTER_PROJECT);
    now = 60; profile_stage(RASTER_DRAW);
    now = 80; profile_stage(RASTER_CONVERT);
    now = 100; profile_stage(RASTER_DMA);
    now = 150; profile_wait();
    now = 200; profile_stage(RASTER_HUD);
    profile_test_tick = 14; profile_frame_end();
    if (memcmp(old, hud_profile_tiles, sizeof(old))) return 3;
    profile_test_tick = 15; profile_frame_end();
    /* All seven buckets are a share of the same 200 scanlines. */
    const unsigned values[PROFILE_STAGES] = {10,15,10,10,25,25,5};
    for (unsigned i = 0; i < PROFILE_STAGES; ++i) if (value_at(i, values[i])) return 4;
    /* PAL throttling, and tick wraparound. */
    profile_test_tick = 0xFFFFFFFAUL;
    profile_init(50);
    memcpy(old, hud_profile_tiles, sizeof(old));
    now += 50; profile_stage(RASTER_DRAW);
    now += 50; profile_test_tick = 5; profile_frame_end();
    if (memcmp(old, hud_profile_tiles, sizeof(old))) return 5;
    profile_test_tick = 6; profile_frame_end();
    if (value_at(RASTER_DRAW, 50) || value_at(RASTER_HUD, 50)) return 6;
    /* Empty intervals must not divide by zero or erase the panel. */
    memcpy(old, hud_profile_tiles, sizeof(old));
    profile_test_tick += 12; profile_frame_end();
    if (memcmp(old, hud_profile_tiles, sizeof(old))) return 7;
    puts("Text profiler: percentages, shared minifont, no bars, throttle, PAL/tick wrap and bounds PASS");
    return 0;
}

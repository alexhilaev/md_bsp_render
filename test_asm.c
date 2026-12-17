#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bsp.h"

static uint8_t pixels[SCREEN_W * SCREEN_H];
static uint32_t tiles[TILE_COUNT * 8 + 2];

int main(void) {
    for (int offset = 0; offset < 4; ++offset) {
        for (int count = 0; count <= SCREEN_H; ++count) {
            memset(pixels, 0xcc, sizeof(pixels));
            draw_column_asm(pixels + 4 + offset, count, FB_COLOR32(0x03030303));
            for (int i = 0; i < 160; ++i) {
                int expected = i >= 4 + offset && i < 4 + offset + count ? FB_PIXEL(3) : 0xcc;
                if (pixels[i] != expected) {
                    printf("column mismatch offset=%d count=%d byte=%d\n", offset, count, i);
                    return 1;
                }
            }
        }
    }
    for (int x = 0; x < SCREEN_W; ++x)
        for (int y = 0; y < SCREEN_H; ++y)
            pixels[x * SCREEN_H + y] = FB_PIXEL((x * 3 + y * 5) & 15);
    tiles[0] = tiles[TILE_COUNT * 8 + 1] = 0xdeadbeef;
    convert_fb_to_tiles_asm(pixels, tiles + 1);
    if (tiles[0] != 0xdeadbeef || tiles[TILE_COUNT * 8 + 1] != 0xdeadbeef) {
        puts("tile converter wrote outside output buffer");
        return 1;
    }
    const uint8_t *packed = (const uint8_t *)(tiles + 1);
    for (int y = 0; y < SCREEN_H; ++y) {
        for (int x = 0; x < DISPLAY_W; ++x) {
            int byte = ((y / 8) * TILE_COLS + x / 8) * 32 + (y % 8) * 4 + (x % 8) / 2;
            int actual = (packed[byte] >> ((x & 1) ? 0 : 4)) & 15;
            if (actual != (pixels[(x / DISPLAY_SCALE_X) * SCREEN_H + y] & 15)) {
                printf("tile mismatch x=%d y=%d got=%d expected=%d\n", x, y, actual, pixels[(x / DISPLAY_SCALE_X) * SCREEN_H + y]);
                return 1;
            }
        }
    }
    printf("Assembly column fill and all %d horizontally doubled pixels: PASS\n", DISPLAY_W * DISPLAY_H);
    return 0;
}

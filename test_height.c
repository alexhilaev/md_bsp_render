#include "bsp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void test_fill_column(uint8_t *dst, int16_t count, uint32_t color);
static int check_fill(void) {
    uint8_t buffer[SCREEN_H + 16];
    for (unsigned color = 0; color < 256; ++color)
        for (unsigned offset = 4; offset < 8; ++offset)
            for (int16_t count = -1; count <= SCREEN_H; ++count) {
                memset(buffer, 0xa5, sizeof(buffer));
                test_fill_column(buffer + offset, count, color * 0x01010101UL);
                for (unsigned i = 0; i < sizeof(buffer); ++i) {
                    unsigned expected = count > 0 && i >= offset && i < offset + count ? color : 0xa5;
                    if (buffer[i] != expected) return 1;
                }
            }
    puts("Inline longword fill: all bytes, alignments, lengths and canaries PASS");
    return 0;
}

extern int16_t test_height_y(int16_t height, int32_t eye, int32_t inverse);
extern int test_height_steps(uint16_t index, int32_t eye, int32_t first,
                             int32_t last, int16_t width, int16_t x, int32_t *result);

static int check_steps(void) {
    static const int32_t depths[] = {0, 1, 255, 256, 257, 32768, 65536};
    static const int32_t eyes[] = {-32768, -1400, 0, 48, 1400, 32767};
    for (uint16_t index = 0; index < seg_count; ++index) {
        const Seg *wall = &segs[index];
        const Sector *front = &sectors[wall->front_sector];
        int16_t h[4] = {front->ceil_h, front->floor_h, front->ceil_h, front->floor_h};
        if (wall->back_sector != NO_SECTOR) {
            const Sector *back = &sectors[wall->back_sector];
            if (back->ceil_h < h[2]) h[2] = back->ceil_h;
            if (back->floor_h > h[3]) h[3] = back->floor_h;
        }
        for (unsigned e = 0; e < sizeof(eyes)/sizeof(eyes[0]); ++e)
            for (unsigned a = 0; a < sizeof(depths)/sizeof(depths[0]); ++a)
                for (unsigned b = 0; b < sizeof(depths)/sizeof(depths[0]); ++b)
                    for (int16_t width = 1; width <= SCREEN_W; width += 1) {
                        int safe = 1;
                        for (unsigned k = 0; k < 4; ++k)
                            if (llabs(((int64_t)h[k] - eyes[e]) * FOCAL_LEN_Y) > 120000) safe = 0;
                        int32_t actual[4];
                        int ok = test_height_steps(index, eyes[e], depths[a], depths[b],
                                                   width, width - 1, actual);
                        if (ok != safe) return 1;
                        if (!ok) continue;
                        for (unsigned k = 0; k < 4; ++k) {
                            int64_t scaled = ((int64_t)h[k] - eyes[e]) * FOCAL_LEN_Y;
                            int64_t first = HALF_H * 65536L - scaled * depths[a] / 4;
                            int64_t last = HALF_H * 65536L - scaled * depths[b] / 4;
                            int64_t step = width > 1 ? (last - first) / (width - 1) : 0;
                            if (actual[k] != first + step * (width - 1)) return 2;
                        }
                    }
    }
    puts("Unclamped 16.16 endpoints, stepping and extreme-height fallback: wide oracle PASS");
    return 0;
}
void draw_column_asm(uint8_t *dst, int16_t count, uint32_t color) {
    while (count-- > 0) *dst++ = color;
}
static int check(int16_t h, int32_t eye, int32_t inverse) {
    /* Wide oracle matches the original two independently rounded terms. */
    int64_t scaled = ((int64_t)h - eye) * FOCAL_LEN_Y;
    int64_t y = HALF_H - (scaled * (inverse / 256) / 1024 +
                          scaled * (inverse % 256) / 262144);
    int16_t expected = y < 0 ? 0 : y > SCREEN_H ? SCREEN_H : y;
    int16_t actual = test_height_y(h, eye, inverse);
    if (actual != expected) {
        fprintf(stderr, "height=%d eye=%ld inverse=%ld: %d != %d\n",
                h, (long)eye, (long)inverse, actual, expected);
        return 1;
    }
    return 0;
}
int main(void) {
    if (check_fill() || check_steps()) return 1;
    static const int32_t depths[] = {0,1,255,256,257,1023,1024,32767,32768,65535,65536};
    for (int32_t h = -32768; h <= 32767; ++h)
        for (unsigned i = 0; i < sizeof(depths)/sizeof(depths[0]); ++i)
            if (check(h, 0, depths[i]) || check(h, -32768, depths[i]) ||
                check(h, 32767, depths[i])) return 1;
    /* Every reciprocal, signed truncation, and both sides of word fast path. */
    static const int16_t heights[] = {-820,-819,-2,-1,0,1,2,819,820};
    for (int32_t inverse = 0; inverse <= 65536; ++inverse)
        for (unsigned i = 0; i < sizeof(heights)/sizeof(heights[0]); ++i)
            if (check(heights[i], 0, inverse) ||
                check(heights[i], 0, -inverse)) return 1;
    puts("Height projection: shifts/word multiply vs wide division oracle PASS");
    return 0;
}

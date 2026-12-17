#include "bsp.h"
#include <stdint.h>
#include <stdio.h>

extern int32_t test_inverse_z(int32_t z);
extern int32_t test_project_offset(int32_t t, int32_t z);
void draw_column_asm(uint8_t *dst, int16_t count, uint32_t color) {
    while (count-- > 0) *dst++ = (uint8_t)color;
}

static int check(int32_t t, int32_t z) {
    int32_t expected = (int64_t)t * FOCAL_LEN_X / z;
    int32_t actual = test_project_offset(t, z);
    if (actual != expected) {
        fprintf(stderr, "Projection t=%ld z=%ld: %ld != %ld\n",
                (long)t, (long)z, (long)actual, (long)expected);
        return 1;
    }
    return 0;
}

int main(void) {
    /* Every table entry and every transverse value in the word-product
     * fast path, both signs, including exact multiples requiring correction. */
    for (int32_t z = 4; z < 4096; ++z) {
        if (test_inverse_z(z) != 262144L / z) return 1;
        for (int32_t t = -65535 / FOCAL_LEN_X;
             t <= 65535 / FOCAL_LEN_X; ++t)
            if (check(t, z)) return 2;
    }
    static const int32_t depths[] = {4, 5, 8, 9, 4095, 4096, 4097, 65535, 131071};
    static const int32_t transverse[] = {
        -131071, -65536, -32768, -1639, -1638, -1,
        0, 1, 1638, 1639, 32767, 65535, 131071
    };
    for (unsigned i = 0; i < sizeof(depths)/sizeof(depths[0]); ++i) {
        if (test_inverse_z(depths[i]) != 262144L / depths[i]) return 3;
        for (unsigned j = 0; j < sizeof(transverse)/sizeof(transverse[0]); ++j)
            if (check(transverse[j], depths[i])) return 4;
    }
    puts("Reciprocal lookup, exact word-product projection and division fallbacks: wide oracle PASS");
    return 0;
}

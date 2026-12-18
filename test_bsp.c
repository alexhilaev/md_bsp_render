#include "bsp.h"
#include <stdio.h>
#include <string.h>

#ifdef HOST_TEST
void draw_column_asm(uint8_t *dst, int16_t count, uint32_t color) {
    if (count <= 0 || count > SCREEN_H || dst < frame_buffer ||
        dst + count > frame_buffer + sizeof(frame_buffer) ||
        (dst - frame_buffer) % SCREEN_H + count > SCREEN_H) __builtin_trap();
    memset(dst, color & 255, count);
}
#endif

extern uint16_t bsp_test_leaves, bsp_test_projected, bsp_test_rejected;

extern const int16_t sin_table[1024], cos_table[1024];

/* At a shared vertex, stable global-depth order and BSP near-side order may
 * assign the boundary pixel to different sectors. Compare full images across
 * CPUs, and compare interior columns against the depth-sorted reference.
 * Cameras exactly on the partition have ambiguous near-plane ownership;
 * those poses remain in the full-image CPU comparison, not the oracle hash. */
static void edge_columns(const Player *p, uint8_t *edges) {
    memset(edges, 0, SCREEN_W);
    int16_t s = sin_table[p->angle], c = cos_table[p->angle];
    for (uint16_t i = 0; i < seg_count; ++i) {
#ifdef BSP_TEST_RIGHT
        uint16_t v1 = segs[i].v2, v2 = segs[i].v1;
#else
        uint16_t v1 = segs[i].v1, v2 = segs[i].v2;
#endif
        int32_t ax = vertices[v1].x - (p->x >> 16);
        int32_t ay = vertices[v1].y - (p->y >> 16);
        int32_t bx = vertices[v2].x - (p->x >> 16);
        int32_t by = vertices[v2].y - (p->y >> 16);
        int32_t az = (ax * c + ay * s) >> 14, bz = (bx * c + by * s) >> 14;
        int32_t at = (ax * s - ay * c) >> 14, bt = (bx * s - by * c) >> 14;
        if (az < 4 && bz < 4) continue;
        if (az < 4) { at += (bt - at) * (4 - az) / (bz - az); az = 4; }
        else if (bz < 4) { bt += (at - bt) * (4 - bz) / (az - bz); bz = 4; }
        int32_t right = HALF_W + at * FOCAL_LEN_X / az;
        int32_t left = HALF_W + bt * FOCAL_LEN_X / bz;
        if (right <= left || right <= 0 || left >= SCREEN_W) continue;
        for (int delta = -1; delta <= 1; ++delta) {
            if (left + delta >= 0 && left + delta < SCREEN_W) edges[left + delta] = 1;
            if (right + delta >= 0 && right + delta < SCREEN_W) edges[right + delta] = 1;
        }
    }
}

int main(void) {
#ifdef BSP_TEST_CHAIN
    if (level_sector_at(-192, 0) != 0 || level_sector_at(192, 0) != 3 ||
#else
    if (level_sector_at(-128, 0) != 0 || level_sector_at(128, 0) != 1 ||
#endif
        level_sector_at(-320, 0) != NO_SECTOR ||
        level_sector_at(128, 192) != NO_SECTOR) {
        fputs("BSP point-sector lookup failed\n", stderr);
        return 1;
    }
    Player p = player_start;
    p.angle = 512;
    render_bsp(&p);
#ifndef BSP_FORCE_FLAT
    if (bsp_test_leaves != 1 || !bsp_test_projected || bsp_test_projected > 4 || !bsp_test_rejected) {
        fprintf(stderr, "Frustum rejection failed: leaves=%u segs=%u rejected=%u\n",
                bsp_test_leaves, bsp_test_projected, bsp_test_rejected);
        return 1;
    }
#endif
    p.angle = 0;
    render_bsp(&p);
#ifndef BSP_FORCE_FLAT
#if defined(BSP_TEST_SOLID) || defined(BSP_TEST_CHAIN)
    if (bsp_test_leaves != 1 || !bsp_test_projected || bsp_test_projected > 4 || !bsp_test_rejected) {
        fputs("Solid wall did not occlude far subtree\n", stderr);
        return 1;
    }
#else
    if (bsp_test_leaves != 2) {
        fputs("Portal incorrectly occluded far room\n", stderr);
        return 1;
    }
    if (frame_buffer[HALF_W * SCREEN_H + HALF_H] !=
        FB_PIXEL(VIEW_DISTANCE > 0 && VIEW_DISTANCE < 448 ? 0 : 7)) {
        fputs("Far room not visible through opening\n", stderr);
        return 1;
    }
#endif
#endif
    /* Inside/outside both rooms, at multiple eye heights and every 16th angle.
     * Deterministic image hashes are compared to the full depth-sorted path. */
    unsigned poses = 0;
    for (int y = -192; y <= 192; y += 96)
        for (int x = -320; x <= 320; x += 64)
            for (int z = 24; z <= 112; z += 44)
                for (int a = 0; a < 1024; a += 16) {
                    p.x = x * 65536L;
                    p.y = y * 65536L;
                    p.z = z * 65536L;
                    p.angle = a;
                    render_bsp(&p);
                    uint8_t edges[SCREEN_W];
                    edge_columns(&p, edges);
                    uint32_t hash = 2166136261UL, full = hash;
                    for (unsigned i = 0; i < sizeof(frame_buffer); ++i) {
                        full = (full ^ (frame_buffer[i] & 15)) * 16777619UL;
                        if (!edges[i / SCREEN_H])
                            hash = (hash ^ (frame_buffer[i] & 15)) * 16777619UL;
                    }
#ifdef BSP_TEST_CHAIN
                    if (x == -128 || x == 128) hash = 0;
#endif
                    if (x == 0) hash = 0;
                    printf("%08lx %08lx\n", (unsigned long)hash, (unsigned long)full);
                    ++poses;
                }
    fprintf(stderr, "BSP visibility sweep: %u poses PASS\n", poses);
    return 0;
}

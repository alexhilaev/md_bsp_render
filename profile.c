#include "raster_profile.h"
#include "hud.h"

#if (defined(VISUAL_PROFILE) && VISUAL_PROFILE) || defined(PROFILE_TEST)
static uint32_t totals[PROFILE_STAGES], last_stamp, update_tick;
static uint16_t active, hz;
static uint8_t initialized;
#ifdef PROFILE_TEST
extern uint32_t profile_test_clock(void);
extern uint32_t profile_test_tick;
#define FRAME_TICK profile_test_tick
static uint32_t clock_lines(void) { return profile_test_clock(); }
#else
extern volatile uint32_t vblank_counter;
#define FRAME_TICK vblank_counter
/* Sample consistently across the VBlank IRQ. During DMA the CPU is stopped;
 * transfers are chunked so no more than one VBlank can be pending. */
static uint32_t clock_lines(void) {
    uint32_t a;
    uint16_t status, saved;
    uint8_t v;
    /* Reading VDP status acknowledges pending VBlank. Account for that IRQ
     * ourselves while masked so a sample cannot silently lose a frame tick. */
    __asm__ volatile (
        "move.w %%sr,%1\n\t"
        "ori.w #0x0700,%%sr\n\t"
        "move.w 0xC00004,%2\n\t"
        "btst #7,%2\n\t"
        "beq.s 1f\n\t"
        "addq.l #1,vblank_counter\n\t"
        "1: move.l vblank_counter,%0\n\t"
        "move.b 0xC00008,%3\n\t"
        "move.w %1,%%sr"
        : "=&d" (a), "=&d" (saved), "=&d" (status), "=&d" (v)
        : : "cc", "memory");
    /* V-counter codes are ambiguous during blanking. Quantize that short
     * region to its midpoint instead of claiming cycle-accurate timings. */
    uint16_t lines = hz == 50 ? 313 : 262;
    uint16_t blank = lines - 224;
    uint16_t phase = (status & 8) ? blank / 2 : blank + v;
    uint32_t stamp = a * lines + phase;
    /* Small boundary races/blank quantization must not create huge deltas. */
    if ((int32_t)(stamp - last_stamp) < 0) stamp = last_stamp;
    return stamp;
}
#endif

void profile_init(uint16_t refresh_hz) {
    hz = refresh_hz;
    active = RASTER_HUD;
    for (uint16_t i = 0; i < PROFILE_STAGES; ++i) totals[i] = 0;
    last_stamp = 0;
    last_stamp = clock_lines();
    update_tick = FRAME_TICK;
    initialized = 1;
}
void profile_stage(uint16_t stage) {
    if (!initialized || stage >= PROFILE_STAGES || stage == active) return;
    uint32_t now = clock_lines();
    totals[active] += now - last_stamp;
    last_stamp = now;
    active = stage;
}
void profile_wait(void) { profile_stage(RASTER_IDLE); }
void profile_frame_end(void) {
    if (!initialized) return;
    uint32_t now = clock_lines();
    totals[active] += now - last_stamp;
    last_stamp = now;
    uint32_t tick = FRAME_TICK;
    if (tick - update_tick < (uint32_t)(hz / 4)) return;
    uint32_t total = 0;
    uint16_t percent[PROFILE_STAGES];
    for (uint16_t i = 0; i < PROFILE_STAGES; ++i) total += totals[i];
    if (total) {
        for (uint16_t i = 0; i < PROFILE_STAGES; ++i)
            percent[i] = (int32_t)(totals[i] * 100UL) / (int32_t)total;
        hud_profile_chart(percent);
    }
    for (uint16_t i = 0; i < PROFILE_STAGES; ++i) totals[i] = 0;
    update_tick = tick;
    /* Chart preparation belongs to HUD work in the next sample window. */
    active = RASTER_HUD;
}
#endif

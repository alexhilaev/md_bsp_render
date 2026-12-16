#ifndef FPS_COUNTER_H
#define FPS_COUNTER_H

#include <stdint.h>

typedef struct {
    uint32_t start_tick;
    int32_t frames;
    int16_t refresh_hz;
    int16_t value;
    uint8_t ready;
} FpsCounter;

void fps_init(FpsCounter *counter, uint32_t tick, int16_t refresh_hz);
/* Call once AFTER each completed frame presentation. */
void fps_record_frame(FpsCounter *counter, uint32_t tick);
void draw_fps(const FpsCounter *counter);

#endif

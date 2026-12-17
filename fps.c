#include "hud.h"
#include "fps.h"

void fps_init(FpsCounter *counter, uint32_t tick, int16_t refresh_hz) {
    counter->start_tick = tick;
    counter->frames = 0;
    counter->refresh_hz = refresh_hz;
    counter->value = 0;
    counter->ready = 0;
}

void fps_record_frame(FpsCounter *counter, uint32_t tick) {
    /* Unsigned subtraction also handles the VBlank counter wrapping. */
    int32_t elapsed = (int32_t)(tick - counter->start_tick);
    ++counter->frames;
    if (elapsed >= counter->refresh_hz) {
        int32_t value = (counter->frames * counter->refresh_hz + elapsed / 2) / elapsed;
        counter->value = value > 99 ? 99 : (int16_t)value;
        counter->ready = 1;
        counter->start_tick = tick;
        counter->frames = 0;
    }
}

void draw_fps(const FpsCounter *counter) {
    char text[] = "FPS --";
    if (counter->ready) {
        text[4] = '0' + counter->value / 10;
        text[5] = '0' + counter->value % 10;
    }
    hud_clear_counter();
    for (uint16_t ch = 0; text[ch]; ++ch) {
        uint16_t glyph = hud_mini_glyph(text[ch]);
        for (uint16_t y = 0; y < 5; ++y)
            for (uint16_t x = 0; x < 3; ++x)
                if (glyph & (1U << (14 - y * 3 - x)))
                    hud_counter_pixel(4 + ch * 4 + x, 1 + y, 7);
    }
}

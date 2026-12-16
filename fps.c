#include "hud.h"
#include "fps.h"

/* Five-bit rows, seven rows per glyph: 0..9 and dash. */
static const uint8_t font[][7] = {
    {14, 17, 19, 21, 25, 17, 14},
    {4, 12, 4, 4, 4, 4, 14},
    {14, 17, 1, 2, 4, 8, 31},
    {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2},
    {31, 16, 16, 30, 1, 1, 30},
    {14, 16, 16, 30, 17, 17, 14},
    {31, 1, 2, 4, 8, 8, 8},
    {14, 17, 17, 14, 17, 17, 14},
    {14, 17, 17, 15, 1, 1, 14},
    {0, 0, 0, 31, 0, 0, 0}
};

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
    uint8_t glyphs[2] = {10, 10};
    if (counter->ready) {
        glyphs[0] = counter->value / 10;
        glyphs[1] = counter->value % 10;
    }
    hud_clear_counter();
    for (int16_t ch = 0; ch < 2; ++ch)
        for (int16_t y = 0; y < 7; ++y)
            for (int16_t x = 0; x < 5; ++x)
                if (font[glyphs[ch]][y] & (16 >> x))
                    hud_counter_pixel(2 + ch * 6 + x, y, 7);
}

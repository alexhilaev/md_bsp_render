#include "hud.h"
#include "raster_profile.h"

uint32_t hud_tiles[HUD_TILE_BYTES / 4];
#if (defined(VISUAL_PROFILE) && VISUAL_PROFILE) || defined(PROFILE_TEST)
uint32_t hud_profile_tiles[HUD_PROFILE_BYTES / 4];
static uint8_t profile_dirty;
#define PROFILE_VRAM (HUD_VRAM + HUD_TILE_BYTES)
#endif

void hud_clear_map(void) {
    for (int16_t i = 0; i < HUD_MAP_TILES * 8; ++i) hud_tiles[i] = 0;
}

void hud_clear_counter(void) {
    for (int16_t i = HUD_MAP_TILES * 8; i < HUD_TILE_COUNT * 8; ++i) hud_tiles[i] = 0;
}

static void tile_pixel(int16_t x, int16_t y, uint8_t color, int16_t columns, int16_t offset) {
    uint8_t *bytes = (uint8_t *)hud_tiles;
    int16_t index = offset + ((y / 8) * columns + x / 8) * 32 + (y & 7) * 4 + (x & 7) / 2;
    int16_t shift = (x & 1) ? 0 : 4;
    bytes[index] = (bytes[index] & ~(15 << shift)) | ((color & 15) << shift);
}

void hud_map_pixel(int16_t x, int16_t y, uint8_t color) {
    if (x >= 0 && x < HUD_MAP_W && y >= 0 && y < HUD_MAP_H)
        tile_pixel(x, y, color, HUD_MAP_COLS, 0);
}

void hud_counter_pixel(int16_t x, int16_t y, uint8_t color) {
    if (x >= 0 && x < HUD_COUNTER_W && y >= 0 && y < HUD_COUNTER_H)
        tile_pixel(x, y, color, HUD_COUNTER_TILES, HUD_MAP_TILES * 32);
}

static void vram_write(uint16_t address) {
    *(volatile uint32_t *)0xC00004 = 0x40000000UL |
        ((uint32_t)(address & 0x3FFF) << 16) | (address >> 14);
}

#if defined(VISUAL_PROFILE) && VISUAL_PROFILE
/* Small chunks ensure the DMA's interrupt mask cannot hide multiple VBlanks. */
static void hud_dma(const uint32_t *src, uint16_t dest, uint16_t bytes) {
    while (bytes) {
        uint16_t n = bytes > 1024 ? 1024 : bytes;
#if VDP_MARGIN_BLANKING
        extern void vdp_wait_dma_margin(void);
        vdp_wait_dma_margin();
#endif
        uint32_t source = (uint32_t)src >> 1;
        volatile uint16_t *ctrl = (volatile uint16_t *)0xC00004;
        *ctrl = 0x8F02;
        *ctrl = 0x9300 | ((n / 2) & 255);
        *ctrl = 0x9400 | (n >> 9);
        *ctrl = 0x9500 | (source & 255);
        *ctrl = 0x9600 | ((source >> 8) & 255);
        *ctrl = 0x9700 | ((source >> 16) & 127);
        uint32_t command = 0x40000080UL |
            ((uint32_t)(dest & 0x3FFF) << 16) | (dest >> 14);
        __asm__ volatile (
            "move.w %%sr,-(%%sp)\n\t"
            "ori.w #0x0700,%%sr\n\t"
            "move.l %0,0xC00004\n\t"
            "1: move.w 0xC00004,%%d0\n\t"
            "btst #7,%%d0\n\t"
            "beq.s 2f\n\t"
            "addq.l #1,vblank_counter\n\t"
            "2: btst #1,%%d0\n\t"
            "bne.s 1b\n\t"
            "move.w (%%sp)+,%%sr"
            : : "d" (command) : "d0", "cc", "memory");
        src += n / 4;
        dest += n;
        bytes -= n;
    }
}
#endif

void hud_upload(void) {
#if defined(VISUAL_PROFILE) && VISUAL_PROFILE
    /* Presentation has just flipped at VBlank. No CRAM writes in the loop. */
#if HUD_MINIMAP_ENABLED
    hud_dma(hud_tiles, HUD_VRAM, HUD_TILE_BYTES);
#else
    hud_dma(hud_tiles + HUD_MAP_TILES * 8, HUD_VRAM + HUD_MAP_TILES * 32,
            HUD_COUNTER_TILES * 32);
#endif
    if (profile_dirty) {
        hud_dma(hud_profile_tiles, PROFILE_VRAM, HUD_PROFILE_BYTES);
        profile_dirty = 0;
    }
#else
    vram_write(HUD_VRAM);
    const uint8_t *bytes = (const uint8_t *)hud_tiles;
#if HUD_MINIMAP_ENABLED
    int16_t start = 0;
#else
    int16_t start = HUD_MAP_TILES * 32;
    vram_write(HUD_VRAM + start);
#endif
    for (int16_t i = start; i < HUD_TILE_BYTES; i += 2)
        *(volatile uint16_t *)0xC00000 = ((uint16_t)bytes[i] << 8) | bytes[i + 1];
#endif
}

void hud_init(void) {
    hud_clear_map();
    hud_clear_counter();
#if defined(VISUAL_PROFILE) && VISUAL_PROFILE
    const uint16_t empty[PROFILE_STAGES] = {0};
    hud_profile_chart(empty);
#endif
    hud_upload();
    /* Both nametables: profiler middle-left, FPS middle-right. */
    for (int16_t bank = 0; bank < 2; ++bank) {
        uint16_t base = 0xC000 + bank * 0x1000;
#if HUD_MINIMAP_ENABLED
        for (int16_t row = 0; row < HUD_MAP_ROWS; ++row) {
            vram_write(base + ((row + 1) * 64 + 1) * 2);
            for (int16_t col = 0; col < HUD_MAP_COLS; ++col)
                *(volatile uint16_t *)0xC00000 = HUD_VRAM / 32 + row * HUD_MAP_COLS + col;
        }
#endif
#if defined(VISUAL_PROFILE) && VISUAL_PROFILE
        /* Text only: x=16..55, y=80..135. */
        for (uint16_t row = 0; row < PROFILE_STAGES; ++row) {
            vram_write(base + ((10 + row) * 64 + 2) * 2);
            for (uint16_t col = 0; col < HUD_PROFILE_W / 8; ++col)
                *(volatile uint16_t *)0xC00000 = PROFILE_VRAM / 32 + row * (HUD_PROFILE_W / 8) + col;
        }
#endif
        /* FPS label/value: x=256..287, y=112..119. */
        vram_write(base + (14 * 64 + 32) * 2);
        for (uint16_t col = 0; col < HUD_COUNTER_TILES; ++col)
            *(volatile uint16_t *)0xC00000 = HUD_VRAM / 32 + HUD_MAP_TILES + col;
    }
}

#if (defined(VISUAL_PROFILE) && VISUAL_PROFILE) || defined(PROFILE_TEST)
static void profile_pixel(uint16_t x, uint16_t y, uint8_t color) {
    uint8_t *p = (uint8_t *)hud_profile_tiles;
    uint16_t index = ((y / 8) * (HUD_PROFILE_W / 8) + x / 8) * 32 + (y & 7) * 4 + (x & 7) / 2;
    uint16_t shift = (x & 1) ? 0 : 4;
    p[index] = (p[index] & ~(15 << shift)) | (color << shift);
}
static void profile_char(uint16_t x, uint16_t y, char c) {
    uint16_t glyph = hud_mini_glyph(c);
    for (uint16_t row = 0; row < 5; ++row)
        for (uint16_t col = 0; col < 3; ++col)
            if (glyph & (1U << (14 - row * 3 - col)))
                profile_pixel(x + col, y + row, 7);
}
void hud_profile_chart(const uint16_t percent[PROFILE_STAGES]) {
    static const char labels[PROFILE_STAGES][5] = {"CULL","PROJ","DRAW","CONV","DMA","WAIT","HUD"};
    for (uint16_t i = 0; i < HUD_PROFILE_BYTES / 4; ++i)
        hud_profile_tiles[i] = 0;
    for (uint16_t row = 0; row < PROFILE_STAGES; ++row) {
        uint16_t y = row * 8 + 1;
        for (uint16_t c = 0; labels[row][c]; ++c)
            profile_char(c * 4, y, labels[row][c]);
        uint16_t value = percent[row] > 100 ? 100 : percent[row];
        profile_char(20, y, '0' + value / 100);
        profile_char(24, y, '0' + value / 10 % 10);
        profile_char(28, y, '0' + value % 10);
        profile_char(32, y, '%');

    }
    profile_dirty = 1;
}
#endif

/* Shared 3x5 minifont for profiler labels, values and FPS. */
uint16_t hud_mini_glyph(char c) {
    static const char keys[] = "0123456789CULPROJDAWXFEITH%S-GNVM";
    static const uint16_t glyph[] = {
        0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7292, 0x7BEF, 0x7BCF, 0x7927, 0x5B6F, 0x4927, 0x7BE4, 0x6BAD, 0x7B6F, 0x126F, 0x6B6E, 0x2BED, 0x5BFD, 0x5AAD, 0x79A4, 0x79A7, 0x7497, 0x7492, 0x5BED, 0x52A5, 0x79CF, 0x01C0, 0x796F, 0x5F6D, 0x5B6A, 0x5FED
    };
    uint16_t i = 0;
    while (keys[i] && keys[i] != c) ++i;
    return keys[i] ? glyph[i] : 0;
}


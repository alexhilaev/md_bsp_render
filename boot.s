#include "render_config.h"

    .section .text.boot
    .align 2

    .global _start
    .global vdp_init
    .global vdp_load_palette
    .global vdp_setup_tilemap
    .global vdp_dma_tiles
    .global vdp_vsync
    .global read_joypad

| Таблица векторов Motorola 68000 (0x000000 - 0x0000FF)
    .long   0x00FFFE00          | Initial Stack Pointer
    .long   _start              | Reset Vector
    .long   _exc_handler        | Bus Error
    .long   _exc_handler        | Address Error
    .long   _exc_handler        | Illegal Instruction
    .long   _exc_handler        | Zero Divide
    .long   _exc_handler        | CHK
    .long   _exc_handler        | TRAPV
    .long   _exc_handler        | Privilege Violation
    .long   _exc_handler        | Trace
    .long   _exc_handler        | Line 1010
    .long   _exc_handler        | Line 1111
    .dcb.l  16, _exc_handler    | Reserved / Spurious / Autovectors 1-3
    .long   _hblank_irq         | Level 4 (H-Blank)
    .long   _exc_handler        | Level 5
    .long   _vblank_irq         | Level 6 (V-Blank)
    .long   _exc_handler        | Level 7
    .dcb.l  32, _exc_handler    | TRAP #0..15 & User vectors

| Стандартный заголовок Sega Mega Drive (0x000100 - 0x0001FF)
    .ascii  "SEGA MEGA DRIVE "
    .ascii  "(C)HOMEBREW 2026"
    .org    0x120, 0x20
    .ascii  "DOOM BSP FLAT-SHADED ENGINE"
    .org    0x150, 0x20
    .ascii  "DOOM BSP FLAT-SHADED ENGINE"
    .org    0x180, 0x20
    .ascii  "GM 00000000-00"
    .word   0x0000              | Checksum
    .ascii  "J               "  | I/O support (3-button joypad)
    .long   0x00000000          | ROM Start
    .long   0x0001FFFF          | ROM End (128 KB, patched by build)
    .long   0x00FF0000          | RAM Start
    .long   0x00FFFFFF          | RAM End
    .org    0x1F0, 0x20         | No SRAM / modem / memo
    .ascii  "JUE             "  | Region: Japan, USA, Europe
    .org    0x200

    .align 2
_exc_handler:
    rte

_vblank_irq:
    move.l  %d0, -(%sp)
    move.w  0xC00004, %d0       | Acknowledge VDP interrupt
    addq.l  #1, vblank_counter
    move.l  (%sp)+, %d0
    rte

| H interrupt at band boundaries (55,111,167,223 in the current layout).
| DMA windows leave a guard before each display-on boundary.
_hblank_irq:
#if VDP_MARGIN_BLANKING
    move.l  %d0, -(%sp)
    move.w  0xC00004, %d0
    btst    #7, %d0
    beq.s   .hint_no_vblank
    addq.l  #1, vblank_counter
.hint_no_vblank:
    moveq   #0, %d0
    move.b  0xC00008, %d0
    cmpi.w  #VDP_VISIBLE_TOP-1, %d0
    blo.s   .hint_off
    cmpi.w  #VDP_VISIBLE_BOTTOM-1, %d0
    bhs.s   .hint_off
    tst.b   display_enabled
    bne.s   .hint_done
    move.w  #0x8174, 0xC00004
    move.b  #1, display_enabled
    bra.s   .hint_done
.hint_off:
    tst.b   display_enabled
    beq.s   .hint_done
    move.w  #0x8134, 0xC00004
    clr.b   display_enabled
.hint_done:
    move.l  (%sp)+, %d0
#endif
    rte

_start:
    move.w  #0x2700, %sr        | Запрет прерываний на время инициализации

    | Разблокировка TMSS (для ревизий Mega Drive Model 1 VA6+ и Model 2)
    move.b  0xA10001, %d0
    andi.b  #0x0F, %d0
    beq.s   .skip_tmss
    move.l  #0x53454741, 0xA14000 | "SEGA"
.skip_tmss:

    | Очистка всей Work RAM (0xFF0000 - 0xFFFFFF)
    lea     0xFF0000, %a0
    move.w  #0x3FFF, %d0
    moveq   #0, %d1
.clear_ram:
    move.l  %d1, (%a0)+
    dbra    %d0, .clear_ram

    | Копирование секции .data из ROM в RAM
    lea     _etext, %a0
    lea     _sdata, %a1
    lea     _edata, %a2
.copy_data:
    cmpa.l  %a2, %a1
    bge.s   .done_data
    move.l  (%a0)+, (%a1)+
    bra.s   .copy_data
.done_data:

    | Инициализация портов геймпада
    move.b  #0x40, 0xA10009

    move.w  #0x2000, %sr        | Разрешаем прерывания (V-Blank)
    jsr     main
.hang:
    bra.s   .hang

| Инициализация регистров VDP (режим 320x224, Plane A = 0xC000)
vdp_init:
    lea     0xC00004, %a0       | VDP Control Port
    move.w  #0x8004, (%a0)      | Keep H interrupts off during setup
    move.w  #0x8174, (%a0)      | Reg 1: Display on, V-Int on, DMA on, V28 (224px)
    move.w  #0x8230, (%a0)      | Reg 2: Plane A nametable = 0xC000
    move.w  #0x833C, (%a0)      | Reg 3: Window = 0xF000
    move.w  #0x8407, (%a0)      | Reg 4: Plane B nametable = 0xE000
    move.w  #0x8578, (%a0)      | Reg 5: Sprite table = 0xF000
    move.w  #0x8700, (%a0)      | Reg 7: Background color = Palette 0, Color 0
    move.w  #0x8B00, (%a0)      | Reg 11: Full screen scroll
    move.w  #0x8C81, (%a0)      | Reg 12: H40 mode (320px wide)
    move.w  #0x8D3F, (%a0)      | Reg 13: H-Scroll table = 0xFC00
    move.w  #0x8F02, (%a0)      | Reg 15: Auto-increment = 2 bytes
    move.w  #0x9001, (%a0)      | Reg 16: Scroll size 64x32 tiles
    move.w  #0x9100, (%a0)      | Reg 17: Window H pos 0
    move.w  #0x9200, (%a0)      | Reg 18: Window V pos 0
#if VDP_MARGIN_BLANKING
    move.w  #0x8134, (%a0)      | Start with display blanked
    clr.b   display_enabled
    move.w  #(0x8A00+VDP_HINT_LINES-1), (%a0) | H interrupt band interval
    move.w  #0x8014, (%a0)      | Enable H interrupt
#endif
    rts

| void vdp_load_palette(const uint16_t *pal_16)
vdp_load_palette:
    move.l  4(%sp), %a1
    lea     0xC00004, %a0
    move.l  #0xC0000000, (%a0)  | CRAM Write at 0x0000
    lea     0xC00000, %a0       | VDP Data Port
    moveq   #15, %d0
.pal_loop:
    move.w  (%a1)+, (%a0)
    dbra    %d0, .pal_loop
    rts

| Centered 160x112 viewport, 20x14 tiles, two nametables.
vdp_setup_tilemap:
    movem.l %d2-%d6, -(%sp)
    moveq   #0, %d5             | Tilemap bank
.map_bank:
    lea     0xC00004, %a0       | Control
    lea     0xC00000, %a1       | Data
    move.w  %d5, %d3
    mulu.w  #TILE_COUNT, %d3
    addq.w  #1, %d3             | Each bank owns TILE_COUNT sequential tiles
    moveq   #0, %d1             | Y = 0..17 (строки окна)
.row_loop:
    | Plane A address: bank + ((Y + VIEW_TILE_Y) * 64 + VIEW_TILE_X) * 2
    move.w  %d1, %d0
    addq.w  #VIEW_TILE_Y, %d0    | Center vertically (56px)
    lsl.w   #6, %d0             | * 64
    addi.w  #VIEW_TILE_X, %d0    | Center horizontally (80px)
    add.w   %d0, %d0            | * 2 байта на тайл
    move.w  %d5, %d6
    lsl.w   #8, %d6
    lsl.w   #4, %d6
    add.w   %d6, %d0            | Bank 1 nametable at 0xD000
    ori.w   #0xC000, %d0

    | Формируем команду записи в VRAM
    move.w  %d0, %d2
    andi.w  #0x3FFF, %d2
    ori.w   #0x4000, %d2
    swap    %d2
    lsr.w   #8, %d0
    lsr.w   #6, %d0
    move.w  %d0, %d2
    move.l  %d2, (%a0)

    moveq   #(TILE_COLS - 1), %d4
.col_loop:
    move.w  %d3, (%a1)
    addq.w  #1, %d3
    dbra    %d4, .col_loop

    addq.w  #1, %d1
    cmpi.w  #TILE_ROWS, %d1
    blt.s   .row_loop
    addq.w  #1, %d5
    cmpi.w  #2, %d5
    blt.w   .map_bank
    move.w  #1, back_bank
    movem.l (%sp)+, %d2-%d6
    rts

| void vdp_dma_tiles(const uint32_t *src, uint16_t num_bytes)
| Upload TILE_BYTES bytes into the hidden VRAM tile bank.
vdp_dma_tiles:
#if VISUAL_PROFILE || VDP_MARGIN_BLANKING
    | Chunks keep DMA stalls below one refresh so VBlank ticks are not lost.
    movem.l %d2-%d4/%a2, -(%sp)
    move.l  20(%sp), %a2
    moveq   #0, %d4
    move.w  26(%sp), %d4
    moveq   #0, %d2
.profile_dma_loop:
    move.l  %d4, %d3
    cmpi.l  #1024, %d3
    bls.s   .profile_dma_size
    move.l  #1024, %d3
.profile_dma_size:
#if VDP_MARGIN_BLANKING
    bsr     vdp_wait_dma_margin
#endif
    move.l  %d3, -(%sp)
    move.l  %a2, -(%sp)
    bsr     vdp_dma_chunk
    addq.l  #8, %sp
    adda.l  %d3, %a2
    add.w   %d3, %d2
    sub.l   %d3, %d4
    bne.s   .profile_dma_loop
    movem.l (%sp)+, %d2-%d4/%a2
    bra     .dma_present
vdp_dma_chunk:
#endif
    move.l  %d2, -(%sp)
    move.l  8(%sp), %d0         | src address
    move.w  14(%sp), %d1        | length in bytes
    lsr.w   #1, %d1             | length in words
    lsr.l   #1, %d0             | src >> 1

    lea     0xC00004, %a0
    move.w  #0x8F02, (%a0)      | Auto-inc = 2

    | Длина DMA (Reg 19, 20)
    move.w  #0x9300, %d2
    move.b  %d1, %d2
    move.w  %d2, (%a0)
    lsr.w   #8, %d1
    move.w  #0x9400, %d2
    move.b  %d1, %d2
    move.w  %d2, (%a0)

    | Адрес источника (Reg 21, 22, 23)
    move.w  #0x9500, %d2
    move.b  %d0, %d2
    move.w  %d2, (%a0)
    lsr.l   #8, %d0
    move.w  #0x9600, %d2
    move.b  %d0, %d2
    move.w  %d2, (%a0)
    lsr.l   #8, %d0
    andi.b  #0x7F, %d0
    move.w  #0x9700, %d2
    move.b  %d0, %d2
    move.w  %d2, (%a0)

    | Upload only into the hidden bank.
#if VISUAL_PROFILE || VDP_MARGIN_BLANKING
    move.w  #VRAM_BANK0, %d2
    tst.w   back_bank
    beq.s   .profile_dma_dest
    move.w  #VRAM_BANK1, %d2
.profile_dma_dest:
    add.w   2(%sp), %d2         | Saved wrapper byte offset
    moveq   #0, %d1
    move.w  %d2, %d1
    lsr.w   #8, %d1
    lsr.w   #6, %d1
    ori.w   #0x0080, %d1
    andi.w  #0x3FFF, %d2
    ori.w   #0x4000, %d2
#else
    move.w  #VDP_BANK0_COMMAND, %d2
    tst.w   back_bank
    beq.s   .dma_command
    move.w  #VDP_BANK1_COMMAND, %d2
#endif
.dma_command:
    | Do not let the IRQ status read reset a half-written VDP command.
    move.w  %sr, -(%sp)
    ori.w   #0x0700, %sr
    move.w  %d2, (%a0)
#if VISUAL_PROFILE || VDP_MARGIN_BLANKING
    move.w  %d1, (%a0)
#else
    move.w  #0x0080, (%a0)
#endif
.dma_wait:
    move.w  (%a0), %d2
#if VISUAL_PROFILE || VDP_MARGIN_BLANKING
    btst    #7, %d2
    beq.s   .profile_no_vblank
    addq.l  #1, vblank_counter
.profile_no_vblank:
#endif
    btst    #1, %d2             | DMA busy
    bne.s   .dma_wait
    move.w  (%sp)+, %sr
#if VISUAL_PROFILE || VDP_MARGIN_BLANKING
    move.l  (%sp)+, %d2
    rts
.dma_present:
    move.l  %d2, -(%sp)
#if VISUAL_PROFILE && STAGE_WAIT_ENABLED
    jsr     profile_wait
#endif
#endif
    | DMA can extend into active display. Flip only on the NEXT VBlank.
#if STAGE_WAIT_ENABLED
    jsr     vdp_vsync
#endif
    lea     0xC00004, %a0
    move.w  #0x8230, %d2
    tst.w   back_bank
    beq.s   .present
    move.w  #0x8234, %d2        | Plane A = 0xD000
.present:
    move.w  %d2, (%a0)
    eori.w  #1, back_bank
    move.l  (%sp)+, %d2
    rts

| Only launch 1024-byte DMA when the blanked margin has enough time left.
| Codes through 244 are safe in both NTSC and PAL VBlank, including their
| repeated counter codes. The last 11 codes are excluded for the DMA guard.
| Caller registers d2-d4/a2 (chunk bookkeeping) are preserved.
    .global vdp_wait_dma_margin
vdp_wait_dma_margin:
#if VDP_MARGIN_BLANKING
.margin_wait:
    moveq   #0, %d0
    move.b  0xC00008, %d0
    cmpi.w  #VDP_VISIBLE_TOP-VDP_DMA_GUARD_LINES, %d0
    bls.s   .margin_ready
    cmpi.w  #VDP_VISIBLE_BOTTOM+1, %d0
    blo.s   .margin_wait
    cmpi.w  #255-VDP_DMA_GUARD_LINES-1, %d0
    bhi.s   .margin_wait
.margin_ready:
    tst.b   display_enabled
    bne.s   .margin_wait
#endif
    rts

vdp_vsync:
    move.l  vblank_counter, %d0
.wait_vb:
    cmp.l   vblank_counter, %d0
    beq.s   .wait_vb
    rts

| uint8_t read_joypad(void) -> возвращает биты: SACBRLDU (активный 1)
read_joypad:
    lea     0xA10003, %a0
    move.b  #0x40, (%a0)        | TH = 1
    nop
    nop
    move.b  (%a0), %d0          | 0 1 C B R L D U
    move.b  #0x00, (%a0)        | TH = 0
    nop
    nop
    move.b  (%a0), %d1          | 0 0 S A 0 0 D U
    andi.b  #0x3F, %d0
    andi.b  #0x30, %d1
    lsl.b   #2, %d1
    or.b    %d1, %d0
    not.b   %d0                 | Инвертируем (1 = нажата)
    rts

    .bss
    .align 2
    .global vblank_counter
vblank_counter:
    .long   0

back_bank:
    .word   0
display_enabled:
    .byte   0
    .align 2

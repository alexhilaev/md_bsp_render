#include "render_config.h"

    .text
    .align 2
    .global draw_column_asm
    .global convert_fb_to_tiles_asm
    .global __mulsi3
    .global __divsi3

| void draw_column_asm(uint8_t *dst, int16_t count, uint32_t color_long)
draw_column_asm:
    move.l  %d2, -(%sp)
    move.l  8(%sp), %a0
    move.w  14(%sp), %d0
    ble.s   .done
    move.l  16(%sp), %d1

    move.l  %a0, %d2
    btst    #0, %d2
    beq.s   .aligned
    move.b  %d1, (%a0)+
    subq.w  #1, %d0
    beq.s   .done

.aligned:
    move.w  %d0, %d2
    lsr.w   #2, %d2
    beq.s   .tail
    subq.w  #1, %d2

.loop4:
    move.l  %d1, (%a0)+
    dbra    %d2, .loop4

.tail:
    andi.w  #3, %d0
    beq.s   .done
    subq.w  #1, %d0
.tail_loop:
    move.b  %d1, (%a0)+
    dbra    %d0, .tail_loop

.done:
    move.l  (%sp)+, %d2
    rts

| void convert_fb_to_tiles_asm(const uint8_t *fb, uint32_t *tile_buf)
| Pack 80x112 column-major pixels into 160x112 VDP tiles.
| Each input pixel supplies two adjacent output nibbles (horizontal 2x).
convert_fb_to_tiles_asm:
    movem.l %d2-%d7/%a2-%a6, -(%sp)
    move.l  48(%sp), %a0
    move.l  52(%sp), %a1
    moveq   #0, %d6
.ty_loop:
    move.l  %a0, %a2
    moveq   #(TILE_COLS - 1), %d5
.tx_loop:
    move.l  %a2, %a3
    lea     SCREEN_H(%a3), %a4
    lea     SCREEN_H(%a4), %a5
    lea     SCREEN_H(%a5), %a6
    moveq   #7, %d7
.py_loop:
    | Four source pixels become XX YY ZZ WW in one 32-bit tile row.
    move.b  (%a3)+, %d0
    move.b  %d0, %d1
    lsl.b   #4, %d0
    or.b    %d1, %d0
    lsl.w   #8, %d0
    move.b  (%a4)+, %d1
    move.b  %d1, %d2
    lsl.b   #4, %d1
    or.b    %d2, %d1
    move.b  %d1, %d0
    swap    %d0

    move.b  (%a5)+, %d2
    move.b  %d2, %d1
    lsl.b   #4, %d2
    or.b    %d1, %d2
    lsl.w   #8, %d2
    move.b  (%a6)+, %d1
    move.b  %d1, %d3
    lsl.b   #4, %d1
    or.b    %d3, %d1
    move.b  %d1, %d2
    move.w  %d2, %d0
    move.l  %d0, (%a1)+
    dbra    %d7, .py_loop
    adda.w  #(4 * SCREEN_H), %a2
    dbra    %d5, .tx_loop
    addq.l  #8, %a0
    addq.w  #1, %d6
    cmpi.w  #TILE_ROWS, %d6
    blt.s   .ty_loop
    movem.l (%sp)+, %d2-%d7/%a2-%a6
    rts

| int32_t __mulsi3(int32_t a, int32_t b) — 32-битное умножение для Motorola 68000
__mulsi3:
    move.w  4(%sp), %d0         | a_hi
    mulu.w  10(%sp), %d0        | a_hi * b_lo
    move.w  6(%sp), %d1         | a_lo
    mulu.w  8(%sp), %d1         | a_lo * b_hi
    add.w   %d1, %d0
    swap    %d0
    clr.w   %d0
    move.w  6(%sp), %d1         | a_lo
    mulu.w  10(%sp), %d1        | a_lo * b_lo
    add.l   %d1, %d0
    rts

| int32_t __divsi3(int32_t a, int32_t b) — знаковое 32-битное деление для Motorola 68000
__divsi3:
    movem.l %d2-%d4, -(%sp)
    move.l  16(%sp), %d0        | dividend (a)
    move.l  20(%sp), %d1        | divisor (b)
    beq.s   .div_zero

    moveq   #0, %d4             | sign flag
    tst.l   %d0
    bpl.s   .a_pos
    neg.l   %d0
    not.b   %d4
.a_pos:
    tst.l   %d1
    bpl.s   .b_pos
    neg.l   %d1
    not.b   %d4
.b_pos:
    cmpi.l  #0xFFFF, %d1
    bhi.s   .slow_div
    move.l  %d0, %d2
    swap    %d2
    cmp.w   %d1, %d2
    bcc.s   .slow_div
    divu.w  %d1, %d0
    andi.l  #0xFFFF, %d0
    bra.s   .apply_sign

.slow_div:
    moveq   #0, %d2             | remainder
    moveq   #31, %d3            | 32 bits
.div_loop:
    add.l   %d0, %d0
    addx.l  %d2, %d2
    cmp.l   %d1, %d2
    bcs.s   .no_sub
    sub.l   %d1, %d2
    addq.w  #1, %d0
.no_sub:
    dbra    %d3, .div_loop

.apply_sign:
    tst.b   %d4
    beq.s   .div_ret
    neg.l   %d0
.div_ret:
    movem.l (%sp)+, %d2-%d4
    rts
.div_zero:
    moveq   #0, %d0
    movem.l (%sp)+, %d2-%d4
    rts

#!/bin/sh
# Validate each optimization step and compare visible renderer colors.
set -eu
cd "$(dirname "$0")"
HOSTCC=${HOSTCC:-cc}
CC=${CC:-m68k-linux-gnu-gcc}
QEMU=${QEMU:-qemu-m68k}
tmp=$(mktemp -d /tmp/converter-tests.XXXXXX)
for mode in 0 1 2 3; do
    "$CC" -DCONVERTER_MODE="$mode" -m68000 -O2 -static -Wl,-z,noexecstack \
        test_asm.c -x assembler-with-cpp draw_col.s -x none -o "$tmp/mode$mode"
    "$QEMU" "$tmp/mode$mode"
    echo "Converter mode $mode: pixel equivalence and output guards PASS"
done
for mode in 0 3; do
    "$HOSTCC" -DCONVERTER_MODE="$mode" -DVIEW_DISTANCE=1024 \
        -DSTAGE_CULL_ENABLED=1 -DSTAGE_PROJ_ENABLED=1 -DSTAGE_DRAW_ENABLED=1 \
        -DHOST_TEST -DBSP_VIS_TEST -O1 -g -fsanitize=address,undefined \
        -fno-sanitize-recover=all test_bsp.c test_bsp_level.c bsp_render.c \
        trig_tables.c -o "$tmp/render$mode"
    "$tmp/render$mode" > "$tmp/render$mode.frames"
done
cmp "$tmp/render0.frames" "$tmp/render3.frames"
echo "Original vs duplicated framebuffer: all BSP palette-index hashes match PASS"

#!/bin/sh
# Original BSP fixtures: frustum rejection, solid occlusion, portal visibility,
# reference interior pixels, and full-frame host/68000 parity.
set -eu
cd "$(dirname "$0")"
HOSTCC=${HOSTCC:-cc}
CC=${CC:-m68k-linux-gnu-gcc}
QEMU=${QEMU:-qemu-m68k}
tmp=$(mktemp -d /tmp/bsp-visibility.XXXXXX)
echo "BSP test artifacts: $tmp"
sources='test_bsp.c test_bsp_level.c bsp_render.c trig_tables.c'
for mode in portal solid chain native; do
    flags=''
    sources='test_bsp.c test_bsp_level.c bsp_render.c trig_tables.c'
    if [ "$mode" = chain ]; then
        flags=-DBSP_TEST_CHAIN
        sources='test_bsp.c test_bsp_chain_level.c bsp_render.c trig_tables.c'
    fi
    if [ "$mode" = solid ]; then flags=-DBSP_TEST_SOLID; fi
    if [ "$mode" = native ]; then flags=-DBSP_TEST_RIGHT; fi
    "$HOSTCC" -DHOST_TEST -DBSP_VIS_TEST $flags -O1 -g \
        -fsanitize=address,undefined -fno-sanitize-recover=all \
        $sources -o "$tmp/$mode"
    "$HOSTCC" -DHOST_TEST -DBSP_VIS_TEST -DBSP_FORCE_FLAT $flags -O2 \
        $sources -o "$tmp/$mode-reference"
    "$tmp/$mode" > "$tmp/$mode.frames"
    "$tmp/$mode-reference" > "$tmp/$mode-reference.frames"
    # Column-edge/partition tie ownership is deliberately not the oracle.
    cut -d ' ' -f 1 "$tmp/$mode.frames" > "$tmp/$mode.interior"
    cut -d ' ' -f 1 "$tmp/$mode-reference.frames" > "$tmp/$mode-reference.interior"
    cmp "$tmp/$mode.interior" "$tmp/$mode-reference.interior"
    "$CC" -m68000 -DBSP_VIS_TEST $flags -O2 -static -Wl,-z,noexecstack \
        $sources -x assembler-with-cpp draw_col.s -x none -o "$tmp/$mode-m68k"
    "$QEMU" "$tmp/$mode-m68k" > "$tmp/$mode-m68k.frames"
    cmp "$tmp/$mode.frames" "$tmp/$mode-m68k.frames"
    echo "BSP $mode: culling, reference interiors, and full-frame CPU parity PASS"
done

# Winding normalization must preserve every pixel, not just interiors.
cmp "$tmp/portal.frames" "$tmp/native.frames"
echo "Left-front and native right-front maps: full-frame equivalence PASS"

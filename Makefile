CC = m68k-linux-gnu-gcc
LD = m68k-linux-gnu-ld
CFLAGS = -m68000 -O2 -fomit-frame-pointer -fno-builtin -ffreestanding -Wall -Wextra
ASFLAGS = -m68000 -x assembler-with-cpp

LEVEL_SOURCE ?= level_data.c
OBJS = boot.o draw_col.o bsp_render.o trig_tables.o level_data.o minimap.o fps.o hud.o main.o
TARGET = doom_bsp.md

all: $(TARGET)

$(OBJS): render_config.h

$(TARGET): $(OBJS) linker.ld Makefile
	$(LD) -T linker.ld $(OBJS) -o $(TARGET)
	python3 -c 'import struct; data = bytearray(open("$(TARGET)", "rb").read()); data += b"\xFF" * ((0x20000 - len(data) % 0x20000) % 0x20000); struct.pack_into(">I", data, 0x1A4, len(data) - 1); csum = sum(struct.unpack(f">{(len(data)-0x200)//2}H", data[0x200:])) & 0xFFFF; struct.pack_into(">H", data, 0x18E, csum); open("$(TARGET)", "wb").write(data)'

boot.o: boot.s
	$(CC) $(ASFLAGS) -c boot.s -o boot.o

draw_col.o: draw_col.s
	$(CC) $(ASFLAGS) -c draw_col.s -o draw_col.o

bsp_render.o: bsp_render.c bsp.h
	$(CC) $(CFLAGS) -c bsp_render.c -o bsp_render.o

trig_tables.o: trig_tables.c
	$(CC) $(CFLAGS) -c $< -o $@

# Recompile even when a newly selected map has an older timestamp.
.PHONY: FORCE
FORCE:

level_data.o: $(LEVEL_SOURCE) bsp.h FORCE
	$(CC) $(CFLAGS) -I. -c $(LEVEL_SOURCE) -o level_data.o

minimap.o: minimap.c bsp.h hud.h
	$(CC) $(CFLAGS) -c minimap.c -o minimap.o

fps.o: fps.c fps.h hud.h
	$(CC) $(CFLAGS) -c fps.c -o fps.o

hud.o: hud.c hud.h
	$(CC) $(CFLAGS) -c hud.c -o hud.o

main.o: main.c bsp.h fps.h hud.h
	$(CC) $(CFLAGS) -c main.c -o main.o

# Host sanitizers plus the real 68000 routines under QEMU.
.PHONY: all clean test
HOSTCC ?= cc
QEMU ?= qemu-m68k
TEST_SOURCES = test_render.c bsp_render.c test_level.c trig_tables.c minimap.c fps.c hud.c

test:
	@set -eu; tmp=$$(mktemp -d /tmp/bsp-tests.XXXXXX); \
	echo "Test artifacts: $$tmp"; \
	$(HOSTCC) -DHOST_TEST -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all $(TEST_SOURCES) -o "$$tmp/host"; \
	"$$tmp/host" sweep; "$$tmp/host" > "$$tmp/host.frames"; \
	$(CC) -m68000 -O2 -static -Wl,-z,noexecstack test_asm.c -x assembler-with-cpp draw_col.s -x none -o "$$tmp/asm"; \
	$(QEMU) "$$tmp/asm"; \
	$(CC) -m68000 -O2 -static -Wl,-z,noexecstack $(TEST_SOURCES) -x assembler-with-cpp draw_col.s -x none -o "$$tmp/m68k"; \
	$(QEMU) "$$tmp/m68k" > "$$tmp/m68k.frames"; \
	cmp "$$tmp/host.frames" "$$tmp/m68k.frames"; \
	echo "128 frames including minimap, host vs 68000: PASS"
	HOSTCC="$(HOSTCC)" CC="$(CC)" QEMU="$(QEMU)" sh ./test_bsp.sh

clean:
	rm -f $(OBJS) $(TARGET) doom_bsp.bin

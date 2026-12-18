CC = m68k-linux-gnu-gcc
LD = m68k-linux-gnu-ld
OBJCOPY = m68k-linux-gnu-objcopy
OBJDUMP = m68k-linux-gnu-objdump
CFLAGS = -m68000 -O3 -fomit-frame-pointer -fno-builtin -ffreestanding -Wall -Wextra
ASFLAGS = -m68000 -x assembler-with-cpp

# make PROFILE=1 enables the stable HUD timing chart; PROFILE=0 disables it.
PROFILE ?= 0
CFLAGS += -DVISUAL_PROFILE=$(PROFILE)
ASFLAGS += -DVISUAL_PROFILE=$(PROFILE)

# Original E1M1 stays in level_data.c and its saved copy level_e1m1.c.
# Restore it with: make LEVEL_SOURCE=level_e1m1.c
LEVEL_SOURCE ?= level_simple.c
OBJS = boot.o draw_col.o bsp_render.o trig_tables.o level_data.o minimap.o fps.o hud.o profile.o main.o
TARGET = doom_bsp.md
ELF = doom_bsp.elf
DUMP = doom_bsp.dump

all: $(TARGET) $(DUMP)

.PHONY: dump
dump: $(DUMP)

$(ELF): $(OBJS) linker.ld Makefile
	$(LD) -T linker.ld --oformat=elf32-m68k $(OBJS) -o $@

$(DUMP): $(ELF)
	$(OBJDUMP) -d -S -t $< > $@

$(OBJS): render_config.h
boot.o bsp_render.o main.o hud.o profile.o: raster_profile.h .profile-config

# Rebuild affected objects when switching modes without requiring make clean.
.profile-config: FORCE
	@printf '%s\n' '$(PROFILE)' | cmp -s - $@ || printf '%s\n' '$(PROFILE)' > $@


$(TARGET): $(ELF)
	$(OBJCOPY) -O binary $< $@
	python3 -c 'import struct; data = bytearray(open("$(TARGET)", "rb").read()); data += b"\xFF" * ((0x20000 - len(data) % 0x20000) % 0x20000); struct.pack_into(">I", data, 0x1A4, len(data) - 1); csum = sum(struct.unpack(f">{(len(data)-0x200)//2}H", data[0x200:])) & 0xFFFF; struct.pack_into(">H", data, 0x18E, csum); open("$(TARGET)", "wb").write(data)'

boot.o: boot.s
	$(CC) $(ASFLAGS) -c boot.s -o boot.o

draw_col.o: draw_col.s
	$(CC) $(ASFLAGS) -c draw_col.s -o draw_col.o

bsp_render.o: bsp_render.c bsp.h inv_z.h inv_dx.h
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

profile.o: profile.c raster_profile.h hud.h
	$(CC) $(CFLAGS) -c profile.c -o profile.o

main.o: main.c bsp.h fps.h hud.h
	$(CC) $(CFLAGS) -c main.c -o main.o

# Host sanitizers plus the real 68000 routines under QEMU.
.PHONY: all clean test
HOSTCC ?= cc
QEMU ?= qemu-m68k
TEST_CPPFLAGS ?= -DVIEW_DISTANCE=1024 -DSTAGE_CULL_ENABLED=1 -DSTAGE_PROJ_ENABLED=1 -DSTAGE_DRAW_ENABLED=1
TEST_SOURCES = test_render.c bsp_render.c test_level.c trig_tables.c minimap.c fps.c hud.c

test:
	@set -eu; tmp=$$(mktemp -d /tmp/bsp-tests.XXXXXX); \
	echo "Test artifacts: $$tmp"; \
	for lod in 0 1; do \
	  $(HOSTCC) $(TEST_CPPFLAGS) -DPORTAL_LOD_TEST -DDISTANT_PORTAL_LOD_ENABLED=$$lod -DDISTANT_PORTAL_LOD_DISTANCE=512 -DDISTANT_PORTAL_LOD_MAX_HEIGHT=16 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all test_portal_lod.c bsp_render.c trig_tables.c -o "$$tmp/portal-lod-host"; \
	  "$$tmp/portal-lod-host"; \
	  $(CC) $(TEST_CPPFLAGS) -DPORTAL_LOD_TEST -DDISTANT_PORTAL_LOD_ENABLED=$$lod -DDISTANT_PORTAL_LOD_DISTANCE=512 -DDISTANT_PORTAL_LOD_MAX_HEIGHT=16 -m68000 -O2 -static -Wl,-z,noexecstack test_portal_lod.c bsp_render.c trig_tables.c -o "$$tmp/portal-lod-m68k"; \
	  $(QEMU) "$$tmp/portal-lod-m68k"; \
	  $(HOSTCC) $(TEST_CPPFLAGS) -DTHIN_SEG_TEST -DDISTANT_THIN_SEG_CULL_ENABLED=$$lod -DDISTANT_THIN_SEG_CULL_DISTANCE=384 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all test_thin_seg.c bsp_render.c trig_tables.c -o "$$tmp/thin-host"; \
	  "$$tmp/thin-host"; \
	  $(CC) $(TEST_CPPFLAGS) -DTHIN_SEG_TEST -DDISTANT_THIN_SEG_CULL_ENABLED=$$lod -DDISTANT_THIN_SEG_CULL_DISTANCE=384 -m68000 -O2 -static -Wl,-z,noexecstack test_thin_seg.c bsp_render.c trig_tables.c -o "$$tmp/thin-m68k"; \
	  $(QEMU) "$$tmp/thin-m68k"; \
	done; \
	$(HOSTCC) $(TEST_CPPFLAGS) -DHOST_TEST -DBSP_VIS_TEST -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all test_simple.c level_simple.c bsp_render.c trig_tables.c -o "$$tmp/simple-host"; \
	"$$tmp/simple-host"; \
	$(CC) $(TEST_CPPFLAGS) -m68000 -DBSP_VIS_TEST -O2 -static -Wl,-z,noexecstack test_simple.c level_simple.c bsp_render.c trig_tables.c -x assembler-with-cpp draw_col.s -x none -o "$$tmp/simple-m68k"; \
	$(QEMU) "$$tmp/simple-m68k"; \
	for stage in CULL PROJ DRAW; do \
	  $(HOSTCC) $(TEST_CPPFLAGS) -USTAGE_$${stage}_ENABLED -DSTAGE_$${stage}_ENABLED=0 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all test_stages.c bsp_render.c test_bsp_level.c trig_tables.c -o "$$tmp/stage-host"; \
	  "$$tmp/stage-host"; \
	  $(CC) $(TEST_CPPFLAGS) -m68000 -USTAGE_$${stage}_ENABLED -DSTAGE_$${stage}_ENABLED=0 -O2 -static -Wl,-z,noexecstack test_stages.c bsp_render.c test_bsp_level.c trig_tables.c -o "$$tmp/stage-m68k"; \
	  $(QEMU) "$$tmp/stage-m68k"; \
	done; \
	$(HOSTCC) $(TEST_CPPFLAGS) -DPROJECTION_TEST -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all test_projection.c bsp_render.c test_level.c trig_tables.c -o "$$tmp/projection-host"; \
	"$$tmp/projection-host"; \
	$(CC) $(TEST_CPPFLAGS) -DPROJECTION_TEST -m68000 -O2 -static -Wl,-z,noexecstack test_projection.c bsp_render.c test_level.c trig_tables.c -o "$$tmp/projection-m68k"; \
	$(QEMU) "$$tmp/projection-m68k"; \
	$(HOSTCC) $(TEST_CPPFLAGS) -DHEIGHT_TEST -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all test_height.c bsp_render.c test_level.c trig_tables.c -o "$$tmp/height-host"; \
	"$$tmp/height-host"; \
	$(CC) $(TEST_CPPFLAGS) -DHEIGHT_TEST -m68000 -O2 -static -Wl,-z,noexecstack test_height.c bsp_render.c test_level.c trig_tables.c -o "$$tmp/height-m68k"; \
	$(QEMU) "$$tmp/height-m68k"; \
	$(HOSTCC) $(TEST_CPPFLAGS) -DPROFILE_TEST -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all test_profile.c profile.c hud.c -o "$$tmp/profile-host"; \
	"$$tmp/profile-host"; \
	$(CC) $(TEST_CPPFLAGS) -DPROFILE_TEST -m68000 -O2 -static -Wl,-z,noexecstack test_profile.c profile.c hud.c -o "$$tmp/profile-m68k"; \
	$(QEMU) "$$tmp/profile-m68k"; \
	$(HOSTCC) $(TEST_CPPFLAGS) -DHOST_TEST -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all $(TEST_SOURCES) -o "$$tmp/host"; \
	"$$tmp/host" sweep; "$$tmp/host" > "$$tmp/host.frames"; \
	$(CC) $(TEST_CPPFLAGS) -m68000 -O2 -static -Wl,-z,noexecstack test_asm.c -x assembler-with-cpp draw_col.s -x none -o "$$tmp/asm"; \
	$(QEMU) "$$tmp/asm"; \
	$(CC) $(TEST_CPPFLAGS) -m68000 -O2 -static -Wl,-z,noexecstack $(TEST_SOURCES) -x assembler-with-cpp draw_col.s -x none -o "$$tmp/m68k"; \
	$(QEMU) "$$tmp/m68k" > "$$tmp/m68k.frames"; \
	cmp "$$tmp/host.frames" "$$tmp/m68k.frames"; \
	echo "128 frames including minimap, host vs 68000: PASS"
	HOSTCC="$(HOSTCC)" CC="$(CC)" QEMU="$(QEMU)" sh ./test_converter.sh
	HOSTCC="$(HOSTCC)" CC="$(CC)" QEMU="$(QEMU)" sh ./test_bsp.sh

clean:
	rm -f $(OBJS) $(TARGET) $(ELF) $(DUMP) doom_bsp.bin .profile-config

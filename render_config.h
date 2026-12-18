#ifndef RENDER_CONFIG_H
#define RENDER_CONFIG_H

/* Shared by C and the preprocessed 68000 assembly. */
/* Master overlay switch: hides minimap, FPS and profiler, but keeps controls.
 * Independent of STAGE_HUD_ENABLED, which is an input/update diagnostic. */
#ifndef HUD_ENABLED
#define HUD_ENABLED 0
#endif
/* Temporary HUD switch: retain map code/tests, skip drawing and transfers. */
#define HUD_MINIMAP_ENABLED 0

/* Converter A/B modes: 0=original loop, 1=unrolled arithmetic,
 * 2=unrolled duplication LUT, 3=unrolled preduplicated framebuffer.
 * Mode 3 removes expansion work entirely; the LUT is an alternative. */
#ifndef CONVERTER_MODE
#define CONVERTER_MODE 3
#endif
#if CONVERTER_MODE < 0 || CONVERTER_MODE > 3
#error CONVERTER_MODE must be 0 through 3
#endif
#if CONVERTER_MODE == 3
#define FB_PIXEL(c) ((c) * 17)
#define FB_COLOR32(c) ((c) * 17UL)
#else
#define FB_PIXEL(c) (c)
#define FB_COLOR32(c) (c)
#endif

/* Diagnostic work switches: 0 bypasses work, 1 enables it.
 * CULL=0 uses the flat reference renderer (no BSP traversal/culling).
 * PROJ=0 skips segment projection, so there are no wall columns to draw.
 * DRAW=0 skips framebuffer clear and column calculations/writes.
 * CONV=0 reuses the previous packed tile buffer (zero-filled at startup).
 * DMA=0 skips viewport upload/presentation; CONV and WAIT stay independent.
 * WAIT=0 permits unsynchronized flips/tearing.
 * HUD=0 freezes input/update and skips the minimap; FPS/profiler stay alive. */
#ifndef STAGE_CULL_ENABLED
#define STAGE_CULL_ENABLED 1
#endif
#ifndef STAGE_PROJ_ENABLED
#define STAGE_PROJ_ENABLED 1
#endif
#ifndef STAGE_DRAW_ENABLED
#define STAGE_DRAW_ENABLED 1
#endif
#ifndef STAGE_CONV_ENABLED
#define STAGE_CONV_ENABLED 1
#endif
#ifndef STAGE_DMA_ENABLED
#define STAGE_DMA_ENABLED 1
#endif
#ifndef STAGE_WAIT_ENABLED
#define STAGE_WAIT_ENABLED 1
#endif
#ifndef STAGE_HUD_ENABLED
#define STAGE_HUD_ENABLED 1
#endif

/* Experimental lossy LOD: discard one-column distant segments, including
 * walls/portals. May expose background or geometry behind small details. */
#ifndef DISTANT_THIN_SEG_CULL_ENABLED
#define DISTANT_THIN_SEG_CULL_ENABLED 1
#endif
#ifndef DISTANT_THIN_SEG_CULL_DISTANCE
#define DISTANT_THIN_SEG_CULL_DISTANCE 384
#endif
#if DISTANT_THIN_SEG_CULL_DISTANCE < 4 || DISTANT_THIN_SEG_CULL_DISTANCE > 32767
#error DISTANT_THIN_SEG_CULL_DISTANCE must be between 4 and 32767
#endif

/* Experimental portal LOD: omit small distant risers/lintels. The maximum
 * height is inclusive. This relaxes occlusion and can reveal hidden geometry. */
#ifndef DISTANT_PORTAL_LOD_ENABLED
#define DISTANT_PORTAL_LOD_ENABLED 1
#endif
#ifndef DISTANT_PORTAL_LOD_DISTANCE
#define DISTANT_PORTAL_LOD_DISTANCE 512
#endif
#ifndef DISTANT_PORTAL_LOD_MAX_HEIGHT
#define DISTANT_PORTAL_LOD_MAX_HEIGHT 16
#endif
#if DISTANT_PORTAL_LOD_DISTANCE < 4 || DISTANT_PORTAL_LOD_DISTANCE > 32767
#error DISTANT_PORTAL_LOD_DISTANCE must be between 4 and 32767
#endif
#if DISTANT_PORTAL_LOD_MAX_HEIGHT < 0 || DISTANT_PORTAL_LOD_MAX_HEIGHT > 32767
#error DISTANT_PORTAL_LOD_MAX_HEIGHT must be between 0 and 32767
#endif

/* Camera-forward far plane in map units; unresolved background is black.
 * 0 restores unlimited distance and the default ceiling/floor background.
 * Keep it configurable for profiling and regression builds. */
#ifndef VIEW_DISTANCE
#define VIEW_DISTANCE 768
#endif
#if VIEW_DISTANCE < 0 || VIEW_DISTANCE > 32767
#error VIEW_DISTANCE must be between 0 and 32767
#endif

/* Turn off VDP display in unused vertical margins for faster DMA. */
#ifndef VDP_MARGIN_BLANKING
#define VDP_MARGIN_BLANKING 0
#endif
#define VDP_VISIBLE_TOP (VIEW_TILE_Y * 8)
#define VDP_VISIBLE_BOTTOM (VDP_VISIBLE_TOP + DISPLAY_H)
/* 1024-byte DMA needs about 6 blank H40 lines; reserve 10 including setup. */
#define VDP_DMA_GUARD_LINES 10
/* Four 56-line bands in the current 224-line layout; fallback for others. */
#if VDP_VISIBLE_TOP * 4 == 224 && DISPLAY_H == VDP_VISIBLE_TOP * 2
#define VDP_HINT_LINES VDP_VISIBLE_TOP
#else
#define VDP_HINT_LINES 1
#endif

#define SCREEN_W 80
#define SCREEN_H 112
#define DISPLAY_SCALE_X 2
#define DISPLAY_W (SCREEN_W * DISPLAY_SCALE_X)
#define DISPLAY_H SCREEN_H
#define TILE_COLS (DISPLAY_W / 8)
#define TILE_ROWS (DISPLAY_H / 8)
#define TILE_COUNT (TILE_COLS * TILE_ROWS)
#define TILE_BYTES (TILE_COUNT * 32)
#define VIEW_TILE_X ((320 - DISPLAY_W) / 16)
#define VIEW_TILE_Y ((224 - DISPLAY_H) / 16)
#define VRAM_BANK0 0x0020
#define VRAM_BANK1 (VRAM_BANK0 + TILE_BYTES)
#define VDP_BANK0_COMMAND (0x4000 + (VRAM_BANK0 & 0x3FFF))
#define VDP_BANK1_COMMAND (0x4000 + (VRAM_BANK1 & 0x3FFF))

#endif

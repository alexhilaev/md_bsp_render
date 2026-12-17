#ifndef RASTER_PROFILE_H
#define RASTER_PROFILE_H

/* Stable HUD profiling: these identifiers are stages, not CRAM colors. */
#define RASTER_CULL    0
#define RASTER_PROJECT 1
#define RASTER_DRAW    2
#define RASTER_CONVERT 3
#define RASTER_DMA     4
#define RASTER_IDLE    5
#define RASTER_HUD     6
#define PROFILE_STAGES 7
#define RASTER_OUTLINE_BLACK 0

#include <stdint.h>
#if (defined(VISUAL_PROFILE) && VISUAL_PROFILE) || defined(PROFILE_TEST)
void profile_init(uint16_t refresh_hz);
void profile_stage(uint16_t stage);
void profile_frame_end(void);
void profile_wait(void);
#define raster_stage(stage) profile_stage(stage)
#else
#define raster_stage(stage) ((void)0)
#define profile_init(hz) ((void)0)
#define profile_frame_end() ((void)0)
#endif

#endif

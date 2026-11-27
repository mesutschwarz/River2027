/* src/assets/bg_tiles.h */
#ifndef BG_TILES_H
#define BG_TILES_H

#include <stdint.h>

/* Base VRAM slot for background playfield tiles */
#define BG_TILE_VRAM_OFFSET 0U
#define BG_TILE_COUNT 36U

/* Symbolic BG tile IDs (edit tile artwork in bg_tiles.c without touching game logic) */
#define BG_TILE_WATER 0U
#define BG_TILE_BANK_SOLID 27U
#define BG_TILE_ROAD_BASE 28U   /* 28..31: road tr=0..3 */
#define BG_TILE_BRIDGE_BASE 32U /* 32..35: bridge tr=0..3 */

extern const uint8_t bg_tile_data[576];

#endif

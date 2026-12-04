/* src/assets/bg_tiles.h */
#ifndef BG_TILES_H
#define BG_TILES_H

#include <stdint.h>

/* Base VRAM slot for background playfield tiles */
#define BG_TILE_VRAM_OFFSET 0U
#define BG_TILE_COUNT 44U

/* Symbolic BG tile IDs. The artwork is in art/<theme>/background.txt and is
 * generated into src/assets/<theme>/bg_tiles.c (tools/gen_assets.py). */
#define BG_TILE_WATER 0U
#define BG_TILE_BANK_SOLID 27U
#define BG_TILE_ROAD_BASE 28U     /* 28..31: road tr=0..3 */
#define BG_TILE_BRIDGE_BASE 32U   /* 32..35: bridge middle columns 9..10, tr=0..3 */
#define BG_TILE_BRIDGE_L_BASE 36U /* 36..39: bridge left column 8, tr=0..3 */
#define BG_TILE_BRIDGE_R_BASE 40U /* 40..43: bridge right column 11, tr=0..3 */

extern const uint8_t bg_tile_data[BG_TILE_COUNT * 16U];

#endif

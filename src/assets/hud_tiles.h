/* src/assets/hud_tiles.h */
#ifndef HUD_TILES_H
#define HUD_TILES_H

#include <stdint.h>
#include "bg_tiles.h"

/* HUD tiles are loaded right after BG tiles in shared $9000 tile memory */
#define HUD_TILE_VRAM_OFFSET BG_TILE_COUNT
#define HUD_TILE_COUNT 32U

#define TILE_HUD_DIGIT_0 (HUD_TILE_VRAM_OFFSET + 0U) /* 0..9 */
#define TILE_HUD_BLANK (HUD_TILE_VRAM_OFFSET + 10U)
#define TILE_HUD_BORDER (HUD_TILE_VRAM_OFFSET + 11U)
#define TILE_HUD_GAUGE_TOP (HUD_TILE_VRAM_OFFSET + 12U)  /* 5 tiles: cols 0..4 */
#define TILE_HUD_GAUGE_BOT (HUD_TILE_VRAM_OFFSET + 17U)  /* 5 tiles: cols 0..4 */
#define TILE_HUD_NEEDLE_TOP (HUD_TILE_VRAM_OFFSET + 22U) /* dynamic VRAM slot */
#define TILE_HUD_NEEDLE_BOT (HUD_TILE_VRAM_OFFSET + 23U) /* dynamic VRAM slot */
#define TILE_HUD_COPY_BASE (HUD_TILE_VRAM_OFFSET + 24U)  /* 6 tiles: cols 0..5 */
#define TILE_HUD_BANG (HUD_TILE_VRAM_OFFSET + 30U)       /* '!' for Atari MaxOut "!!!!!!" */
#define TILE_HUD_LETTER_P (HUD_TILE_VRAM_OFFSET + 31U)   /* 'P' for the 1P/2P indicator */
#define HUD_GAUGE_DATA_OFFSET ((TILE_HUD_GAUGE_TOP - HUD_TILE_VRAM_OFFSET) * 16U)

extern const uint8_t hud_tile_data[HUD_TILE_COUNT * 16U];

#endif

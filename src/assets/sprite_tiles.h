/* src/assets/sprite_tiles.h */
#ifndef SPRITE_TILES_H
#define SPRITE_TILES_H

#include <stdint.h>

#define SPRITE_TILE_COUNT 21U

#define SPR_JET_STRAIGHT_T 0U
#define SPR_JET_STRAIGHT_B 1U
#define SPR_JET_MOVE_T 2U
#define SPR_JET_MOVE_B 3U
#define SPR_JET_EXPLODE_T 4U
#define SPR_JET_EXPLODE_B 5U
#define SPR_MISSILE 6U
#define SPR_PLANE 7U
#define SPR_HELI0 8U
#define SPR_HELI1 9U
#define SPR_SHIP_L 10U
#define SPR_SHIP_R 11U
#define SPR_FUEL_T 12U
#define SPR_FUEL_M 13U
#define SPR_FUEL_B 14U
#define SPR_HOUSE_TL 15U
#define SPR_HOUSE_TR 16U
#define SPR_HOUSE_BL 17U
#define SPR_HOUSE_BR 18U
#define SPR_EXPLOSION1 19U
#define SPR_EXPLOSION2 20U

extern const uint8_t sprite_tile_data[336];

#endif

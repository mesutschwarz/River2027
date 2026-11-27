/* src/river_map.h */
#ifndef RIVER_MAP_H
#define RIVER_MAP_H

#include <stdint.h>
#include "river_gen.h"

/* Maps a RiverBlock's tile row tr (0=bottom .. 3=top) to 20 BG tile indices */
void river_build_tile_row(const RiverBlock *b, uint8_t tr, uint8_t out_tiles[20]);

#endif

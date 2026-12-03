/* test/gb/cgb.h - minimal host-side mock of GBDK-2020 <gb/cgb.h> (syntax checks only) */
#ifndef MOCK_GB_CGB_H
#define MOCK_GB_CGB_H

#include <stdint.h>

typedef uint16_t palette_color_t;
#define RGB8(r, g, b) ((palette_color_t)((((uint16_t)(b) >> 3) << 10) | (((uint16_t)(g) >> 3) << 5) | ((uint16_t)(r) >> 3)))

void set_bkg_palette(uint8_t first_palette, uint8_t nb_palettes, const palette_color_t *rgb_data);
void set_sprite_palette(uint8_t first_palette, uint8_t nb_palettes, const palette_color_t *rgb_data);

#endif

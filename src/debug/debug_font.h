/* src/debug/debug_font.h - debug menu font (src/debug/debug_font.c) */
#ifndef DEBUG_FONT_H
#define DEBUG_FONT_H

#include <stdint.h>

/* Glyph order of debug_font_data[] */
#define DEBUG_FONT_CHARS " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ<>-.:/+="
#define DEBUG_FONT_COUNT 45U

/* BG/window tile slots of the font: right after the HUD tiles (76..120).
 * Slots 0..127 of the $9000 area are BG-only, sprites are not affected. */
#define DEBUG_FONT_VRAM 76U

extern const uint8_t debug_font_data[DEBUG_FONT_COUNT * 8U];

#endif

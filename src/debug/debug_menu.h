/* src/debug/debug_menu.h - in-game debug menu (SELECT), CFG_DEBUG builds only */
#ifndef DEBUG_MENU_H
#define DEBUG_MENU_H

#include <stdint.h>
#include "../game_logic.h"

/* Boot (display off): loads the font tiles and, on CGB, the window
 * attribute rows used by the menu. */
void debug_menu_init(uint8_t cgb);

/* Call once per frame with the raw joypad. Opens the menu on a SELECT
 * press, handles it while open and returns 1 while the game must stay
 * paused (including the frame on which it closes). */
uint8_t debug_menu_update(GameState *g, uint8_t pad, uint8_t prev_pad);

#endif

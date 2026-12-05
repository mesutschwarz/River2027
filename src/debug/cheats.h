/* src/debug/cheats.h - developer cheats, autopilot and level warp
 *
 * Hardware-independent (no GBDK calls): compiled into the ROM when
 * CFG_DEBUG is 1 and unit-tested on the host by test/test_runner.c.
 * The game core (game_logic.c) only knows the GameState.cheats bits and
 * the pre_collision_hook pointer; everything else lives here.
 */
#ifndef CHEATS_H
#define CHEATS_H

#include <stdint.h>
#include "../game_logic.h"

/* Debug-only behaviour flags kept in this module (cheats_flags) */
#define DBG_BANK_GUARD 0x01 /* banks and islands push the jet back into the river */
#define DBG_AUTOPILOT 0x02  /* the jet flies, steers, refuels, shoots and restarts by itself */

/* Slow motion: the game advances one frame out of 1 << cheats_slowmo */
#define SLOWMO_OFF 0
#define SLOWMO_HALF 1
#define SLOWMO_QUARTER 2

/* Everything switched on by the WATCH MODE preset */
#define WATCH_CHEATS (CHEAT_GOD | CHEAT_INF_FUEL | CHEAT_INF_LIVES)
#define WATCH_FLAGS (DBG_BANK_GUARD | DBG_AUTOPILOT)

extern uint8_t cheats_flags;
extern uint8_t cheats_slowmo;

/* Installs the bank-guard hook and applies CFG_DEBUG_BOOT_CHEATS.
 * Call once after game_boot(). */
void cheats_init(GameState *g);

/* Filters the joypad every frame before game_step_frame(): removes SELECT
 * (reserved for the debug menu) and, with the autopilot on, adds the
 * autopilot's buttons. A D-pad direction pressed by the player overrides
 * the autopilot's steering for that frame. */
uint8_t cheats_input(GameState *g, uint8_t joy);

/* 1 if game_step_frame() should run this frame (slow motion). */
uint8_t cheats_step_due(void);

/* Restarts the current player at the start of level 1..48 (keeps score and
 * jets; starts a new game first when called on the title / game-over
 * screen). */
void cheats_warp(GameState *g, uint8_t level);

/* 1 if every WATCH MODE option is on. */
uint8_t cheats_watch_on(const GameState *g);
/* Switches all WATCH MODE options on (on = 1) or off (on = 0). */
void cheats_set_watch(GameState *g, uint8_t on);

#endif

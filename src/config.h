/* src/config.h - River Raid GB: every tunable setting in one place
 *
 * All values below are the DEFAULTS of the game. They reproduce the Atari
 * 2600 River Raid behaviour (plus the Game Boy specific choices made in this
 * port); change them to experiment, rebuild, and play.
 *
 *   - Most values can also be overridden from the command line without
 *     editing this file, e.g.   make CFG="-DCFG_START_LIVES=5"
 *   - The host tests (make test) check Atari behaviour with these defaults
 *     (golden values, scroll-in, scoring); a changed value may make a test
 *     fail on purpose. Values marked [ATARI] are original Atari 2600 values.
 *   - Units: "fuel units" = fuel_hi steps (255 = full tank, the needle has
 *     32 positions), "tens" = score in units of 10 points, speed_y = sub-pixel
 *     scroll speed (256 = 1 scanline per scroll iteration, 2 iterations per
 *     frame), x = screen pixels (0 = left edge).
 *
 * C89 / SDCC: plain #defines only, no code.
 */
#ifndef CONFIG_H
#define CONFIG_H

/* ===================================================================== */
/* Developer tools                                                        */
/* ===================================================================== */

/* 1 = debug menu on SELECT + cheat hooks (src/debug/), 0 = pure game:
 * SELECT toggles guided / straight missiles in flight and 1P / 2P on the
 * title screen (Atari behaviour), no debug code in the ROM.
 * Build without it:  make DEBUG=0 */
#ifndef CFG_DEBUG
#define CFG_DEBUG 1
#endif

/* Cheats switched on at power-on (CHEAT_* bits of game_logic.h, debug builds
 * only), e.g. -DCFG_DEBUG_BOOT_CHEATS=0x07 for god mode + infinite fuel +
 * infinite lives. Default: none. */
#ifndef CFG_DEBUG_BOOT_CHEATS
#define CFG_DEBUG_BOOT_CHEATS 0x00
#endif

/* Autopilot: how far ahead of the jet's nose it looks to choose its course
 * (scanlines). Larger = turns earlier into bends and island forks. */
#ifndef CFG_AUTOPILOT_LOOKAHEAD
#define CFG_AUTOPILOT_LOOKAHEAD 20
#endif

/* Autopilot without god mode: enemies closer than this (scanlines above the
 * jet's nose) make it slow down and side-step them. */
#ifndef CFG_AUTOPILOT_DODGE
#define CFG_AUTOPILOT_DODGE 40
#endif

/* Autopilot steers to fuel depots in its lane below this fuel level
 * (fuel units, 0..255; ignored when infinite fuel is on). */
#ifndef CFG_AUTOPILOT_FUEL_SEEK
#define CFG_AUTOPILOT_FUEL_SEEK 0x90
#endif

/* Bank guard: maximum distance (pixels) the jet is pushed sideways in one
 * frame to keep it out of the banks. */
#ifndef CFG_BANK_GUARD_RANGE
#define CFG_BANK_GUARD_RANGE 12
#endif

/* Rapid fire cheat: missile speed in pixels per frame (normal: CFG_MISSILE_SPEED).
 * Only one missile exists at a time (Atari rule), so a faster missile means
 * more shots per second. Keep it <= 14 or it can skip over 8 px enemies. */
#ifndef CFG_RAPID_MISSILE_SPEED
#define CFG_RAPID_MISSILE_SPEED 12
#endif

/* ===================================================================== */
/* Controls                                                               */
/* ===================================================================== */

/* 1 = crisp Game Boy D-pad: the jet starts moving sideways at once (default).
 * 0 = exact Atari 2600 8-frame horizontal ramp-up [ATARI]. */
#ifndef CFG_CRISP_CONTROLS
#define CFG_CRISP_CONTROLS 1
#endif

/* Missile mode at the start of every game: 1 = guided (Atari "Novice",
 * follows the jet sideways), 0 = straight (Atari "Expert"). [ATARI: 1] */
#ifndef CFG_GUIDED_MISSILE
#define CFG_GUIDED_MISSILE 1
#endif

/* ===================================================================== */
/* Jet                                                                    */
/* ===================================================================== */

/* Jet x position (left edge, pixels) after every (re)spawn: river centre. */
#ifndef CFG_JET_START_X
#define CFG_JET_START_X 76
#endif

/* Scroll speed speed_y: slowest (D-pad down), cruise (no input) and fastest
 * (D-pad up), and the change per frame. [ATARI: 64 / 128 / 254 / 2]
 * 64 = 0.5, 128 = 1, 254 = 2 scanlines per frame. Keep the values even. */
#ifndef CFG_SPEED_MIN
#define CFG_SPEED_MIN 64
#endif
#ifndef CFG_SPEED_CRUISE
#define CFG_SPEED_CRUISE 128
#endif
#ifndef CFG_SPEED_MAX
#define CFG_SPEED_MAX 254
#endif
#ifndef CFG_SPEED_STEP
#define CFG_SPEED_STEP 2
#endif

/* Missile speed (pixels per frame). [ATARI: 6] Values above 6 can make the
 * missile skip over 8 px tall enemies. */
#ifndef CFG_MISSILE_SPEED
#define CFG_MISSILE_SPEED 6
#endif

/* ===================================================================== */
/* Fuel                                                                   */
/* ===================================================================== */

/* Fuel burnt per frame (1/256 fuel units). [ATARI: 0x20]
 * 0x20 = a full tank lasts 2,048 frames (34 s); 0x30 = 23 s; 0x10 = 68 s. */
#ifndef CFG_FUEL_DRAIN
#define CFG_FUEL_DRAIN 0x20
#endif

/* Fuel added per frame while flying over a fuel depot (fuel units). [ATARI: 2] */
#ifndef CFG_REFUEL_STEP
#define CFG_REFUEL_STEP 2
#endif

/* Low-fuel warning beep below this level (fuel units, sound.c). */
#ifndef CFG_LOW_FUEL_WARNING
#define CFG_LOW_FUEL_WARNING 0x40
#endif

/* ===================================================================== */
/* Lives and score                                                        */
/* ===================================================================== */

/* Jets per player at the start of a game (the HUD counts the reserve jets
 * after the first spawn) and the maximum (one HUD digit). [ATARI: 3 / 9] */
#ifndef CFG_START_LIVES
#define CFG_START_LIVES 3
#endif
#ifndef CFG_MAX_LIVES
#define CFG_MAX_LIVES 9
#endif

/* Points per destroyed object, in tens (10 = 100 points). [ATARI]
 * A bonus jet is awarded every 10,000 points (Atari rule, fixed). */
#ifndef CFG_SCORE_PLANE
#define CFG_SCORE_PLANE 10
#endif
#ifndef CFG_SCORE_HELI
#define CFG_SCORE_HELI 6
#endif
#ifndef CFG_SCORE_SHIP
#define CFG_SCORE_SHIP 3
#endif
#ifndef CFG_SCORE_FUEL
#define CFG_SCORE_FUEL 8
#endif
#ifndef CFG_SCORE_BRIDGE
#define CFG_SCORE_BRIDGE 50
#endif

/* ===================================================================== */
/* Level generator (river_gen.c) - changing these changes every river      */
/* ===================================================================== */

/* 16-bit start seed of the level generator. [ATARI: 0x14 / 0xA8] Any other
 * value (not both 0) gives a completely different river; host tests [1], [2]
 * and [10] expect the Atari seed. */
#ifndef CFG_SEED_LO
#define CFG_SEED_LO 0x14
#endif
#ifndef CFG_SEED_HI
#define CFG_SEED_HI 0xA8
#endif

/* ===================================================================== */
/* Effects                                                                */
/* ===================================================================== */

/* Frames the screen flashes after a bridge is destroyed. [ATARI: 23] */
#ifndef CFG_BRIDGE_FLASH_FRAMES
#define CFG_BRIDGE_FLASH_FRAMES 23
#endif

#endif

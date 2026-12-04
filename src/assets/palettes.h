/* src/assets/palettes.h - CGB palette slots shared by all graphics themes
 *
 * The colours themselves live in the theme: art/<theme>/palettes.txt is turned
 * into src/assets/<theme>/theme.h by tools/gen_assets.py (selected with
 * `make THEME=<theme>`). The DMG ignores these palettes and shows colour
 * index 0..3 as white / light grey / dark grey / black.
 */
#ifndef PALETTES_H
#define PALETTES_H

/* Background palettes (CGB attribute map) */
#define PAL_BRIGHT 0   /* section colour A: river, banks, road edge row */
#define PAL_DARK 1     /* section colour B (alternates at every bridge) */
#define PAL_ROAD 2     /* road block tile rows tr 0..2, columns 0..7 / 12..19 */
#define PAL_BRIDGE 3   /* road block tile rows tr 0..2, columns 8..11 */
#define PAL_HUD 4      /* window rows 1..2: fuel gauge */
#define PAL_HUD_TEXT 5 /* window rows 0 and 3: score, lives, logo, player */
#define BG_PAL_COUNT 6
#define BG_FLASH_PAL_COUNT 4 /* palettes 0..3 are swapped when a bridge is hit */

/* Sprite palettes */
#define SPAL_JET 0 /* player jet, missile, crash debris */
#define SPAL_ENEMY 1 /* tanker ship */
#define SPAL_FUEL 2
#define SPAL_HOUSE 3
#define SPAL_EXPLOSION 4
#define SPAL_HELI 5
#define SPAL_PLANE 6
#define SPAL_TREE 7
#define SPR_PAL_COUNT 8

/* Bridge columns of a road row */
#define BRIDGE_COL_FIRST 8
#define BRIDGE_COL_LAST 11

#endif

#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H

#include <stdint.h>
#include "river_gen.h"

#define VIEWPORT_HEIGHT 112 /* 14 tiles above Window HUD (WY=112) */
#define JET_SCREEN_Y 92     /* bottom-anchored ~20px above HUD */
#define JET_HEIGHT 13
#define JET_WIDTH 8
#define NUM_ACTIVE_BLOCKS 6
#define BLOCK_HEIGHT 32
#define INTRO_SCROLL_VAL 48

typedef struct
{
    RiverBlock blk;
    uint16_t world_y_bot; /* bottom of this 32px block in world coords */
    uint8_t moving;       /* ENEMY_MOVE_FLAG */
    uint8_t patrol_guard; /* PATROL_FLAG */
    uint8_t active;       /* 1 if slot populated */
} ActiveBlock;

typedef enum
{
    MODE_RUNNING = 0,
    MODE_INTRO_SCROLL = 48, /* waiting for player input */
    MODE_SCROLL_IN = 127,   /* counts 127 -> 48 */
    MODE_EXPLODING = 223,   /* 0xDF counts 223 -> 128 */
    MODE_GAME_OVER = 255
} GameModeState;

typedef struct
{
    RiverGenState gen;
    ActiveBlock slots[NUM_ACTIVE_BLOCKS];

    uint16_t world_y; /* bottom of viewport in upward world coords */
    uint8_t pos_y_lo; /* fractional scroll accumulator */

    uint8_t player_x; /* 0..152 */
    uint8_t dx_speed;
    uint8_t speed_x;
    uint8_t speed_y; /* 64..254, cruise 128 */
    uint8_t jet_reflect;
    uint8_t jet_tilted;

    uint8_t missile_active;
    uint8_t missile_x;
    uint8_t missile_y; /* screen Y (0..111) */
    uint8_t guided_missile;
    uint8_t initial_spawn;

    uint8_t fuel_hi;
    uint8_t fuel_lo;
    uint8_t lives;
    uint8_t score_digits[6]; /* [0]=100k .. [5]=1, avoids 32-bit div on SM83 */
    uint8_t hud_dirty;       /* bit0=score, bit1=fuel, bit2=lives */

    uint8_t frame_cnt;
    uint8_t rng8;
    uint8_t game_mode;
    uint8_t bridge_flash;
    uint8_t bridge_destroyed_flag;
    uint16_t destroyed_bridge_wy;

    /* Streaming flags for main.c (1 tile row/frame during scroll, full redraw on respawn) */
    uint8_t full_redraw_needed;
    uint8_t new_block_pending;
    RiverBlock new_block;
    uint16_t new_block_wy;
} GameState;

void game_init(GameState *g);
void game_step_frame(GameState *g, uint8_t joy, uint8_t prev_joy);

#endif
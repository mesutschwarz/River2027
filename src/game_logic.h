#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H

#include <stdint.h>
#include "config.h"
#include "river_gen.h"

#define VIEWPORT_HEIGHT 112 /* 14 tiles above Window HUD (WY=112) */
#define JET_SCREEN_Y 92     /* bottom-anchored ~20px above HUD */
#define JET_HEIGHT 13
#define JET_WIDTH 8
#define NUM_ACTIVE_BLOCKS 6
#define BLOCK_HEIGHT 32
#define INTRO_SCROLL_VAL 48

/* world_y rebase (see CHANGELOG / Technical.md 4.B): once world_y reaches
 * WORLD_Y_REBASE_AT, WORLD_Y_REBASE_BY is subtracted from every world
 * coordinate. 0x8000 is a multiple of 256 (BG ring) and 32 (block height),
 * so SCY and wy_to_bg_row() are unaffected. */
#define WORLD_Y_REBASE_AT 0xC000U
#define WORLD_Y_REBASE_BY 0x8000U

/* hud_dirty bits */
#define HUD_DIRTY_SCORE 0x01
#define HUD_DIRTY_FUEL 0x02
#define HUD_DIRTY_LIVES 0x04
#define HUD_DIRTY_PLAYER 0x08
#define HUD_DIRTY_ALL 0x0F

/* score_digits[] value rendered as '!' (Atari MaxOut "!!!!!!") */
#define SCORE_DIGIT_BANG 0xFF

/* sfx_events bits (consumed by sound.c, cleared every frame by game_step_frame) */
#define SFX_FIRE 0x01
#define SFX_ENEMY_HIT 0x02
#define SFX_JET_CRASH 0x04
#define SFX_REFUEL 0x08
#define SFX_BONUS_LIFE 0x10
#define SFX_BRIDGE_HIT 0x20

#define MAX_PLAYERS 2

/* Cheat hooks: GameState.cheats bits. Only src/debug/cheats.c sets them
 * (debug menu, CFG_DEBUG builds); 0 = normal Atari rules. game_logic.c reads
 * them at a few marked "DEBUG HOOK" points and never contains cheat logic
 * itself. With CFG_DEBUG 0 the checks compile to nothing. */
#define CHEAT_GOD 0x01        /* jet cannot die: rammed enemies / bridges explode, banks and empty tank are harmless */
#define CHEAT_INF_FUEL 0x02   /* no fuel is burnt */
#define CHEAT_INF_LIVES 0x04  /* respawns do not use up jets */
#define CHEAT_FREEZE 0x08     /* ships, helicopters and planes stop moving */
#define CHEAT_RAPID_FIRE 0x10 /* missile flies at CFG_RAPID_MISSILE_SPEED: twice the shots */

#if CFG_DEBUG
#define CHEAT(g, flag) ((g)->cheats & (flag))
#else
#define CHEAT(g, flag) 0
#endif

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

/* Per-player state swapped in 2-player mode (Atari SwapPlayers). */
typedef struct
{
    uint8_t level;
    uint8_t random_lo_save;
    uint8_t random_hi_save;
    uint8_t random_lo_save2;
    uint8_t random_hi_save2;
    uint8_t lives;
    uint8_t score_digits[6];
    uint8_t initial_spawn;
    uint8_t out; /* 1 = this player's game is over */
} PlayerState;

typedef struct GameState_s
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
    uint8_t hud_dirty;       /* HUD_DIRTY_* bits */

    uint8_t frame_cnt;
    uint8_t rng8;
    uint8_t game_mode;
    uint8_t bridge_flash;
    uint8_t bridge_destroyed_flag;
    uint16_t destroyed_bridge_wy;

    /* Title / player selection and 2-player alternation */
    uint8_t attract;     /* 1 = title state: START begins, SELECT picks 1P/2P */
    uint8_t num_players; /* 1 or 2 */
    uint8_t cur_player;  /* 0 or 1 */
    uint8_t maxed_out;   /* 1 = score passed 999,990 ("!!!!!!") */
    PlayerState players[MAX_PLAYERS];

    /* Sound events raised this frame (SFX_* bits) */
    uint8_t sfx_events;
    uint8_t refueling; /* 1 while the jet overlaps a fuel depot */

    /* Streaming flags for main.c (1 tile row/frame during scroll, full redraw on respawn) */
    uint8_t full_redraw_needed;
    uint8_t new_block_pending;
    RiverBlock new_block;
    uint16_t new_block_wy;

    /* Debug / cheat hooks (see CHEAT_* above). Both stay 0 in normal play;
     * game_init() does not touch them, so cheats survive a new game. */
    uint8_t cheats;
    /* Called by game_step_frame() after movement and scrolling, right before
     * the collision checks (debug bank guard). NULL = nothing. */
    void (*pre_collision_hook)(struct GameState_s *g);
} GameState;

/* Power-on: draws the first section and waits in the title state. */
void game_boot(GameState *g);
/* Starts a new game for g->num_players players. */
void game_init(GameState *g);
void game_step_frame(GameState *g, uint8_t joy, uint8_t prev_joy);

/* Restarts the current section of the current player (same as after a crash,
 * but without using up a jet when g->initial_spawn is set). Used by the debug
 * level warp. */
void game_respawn(GameState *g);

/* 1 if the horizontal span [x0, x1) touches a bank or island of block b at
 * double-scanline y (0..15, bottom to top). Used by the collision code and
 * by the debug autopilot / bank guard. */
uint8_t game_hits_playfield_row(const RiverBlock *b, uint8_t y, uint8_t x0, uint8_t x1);

#endif

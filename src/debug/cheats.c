/* src/debug/cheats.c - developer cheats, autopilot and level warp
 *
 * Only compiled into debug builds (CFG_DEBUG 1). No GBDK calls: the host
 * tests (test/test_runner.c [11]) run this file unchanged.
 *
 * How it plugs into the game without touching the game rules:
 *   - GameState.cheats (CHEAT_* bits): read by game_logic.c at its
 *     "DEBUG HOOK" points (god mode, infinite fuel / lives, freeze, rapid fire).
 *   - GameState.pre_collision_hook: guard_hook() below runs every running
 *     frame right before the collision checks (bank guard, fuel top-up).
 *   - cheats_input(): filters the joypad before game_step_frame()
 *     (autopilot, SELECT reserved for the debug menu).
 *   - cheats_step_due(): main.c skips game frames for slow motion.
 *   - cheats_warp(): rebuilds the generator state of any level.
 *
 * C89 / SDCC style: declarations at the top of each block, no inline.
 */
#include "cheats.h"

#ifndef J_RIGHT
#define J_RIGHT 0x01
#define J_LEFT 0x02
#define J_UP 0x04
#define J_DOWN 0x08
#define J_A 0x10
#define J_B 0x20
#define J_SELECT 0x40
#define J_START 0x80
#endif

#define JET_MAX_X 152
#define JET_CENTRE_X 76
/* world y of the jet's bottom row relative to world_y (see check_collisions) */
#define JET_WY_OFS (VIEWPORT_HEIGHT - 1 - JET_SCREEN_Y)

uint8_t cheats_flags;
uint8_t cheats_slowmo;
static uint8_t slow_cnt;

/* Block containing world line wy; *row = double-scanline 0..15. NULL if none. */
static const ActiveBlock *block_at(const GameState *g, uint16_t wy, uint8_t *row)
{
    uint8_t i;
    const ActiveBlock *ab;
    uint16_t d;

    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        ab = &g->slots[i];
        d = (uint16_t)(wy - ab->world_y_bot);
        if (ab->active && wy >= ab->world_y_bot && d < BLOCK_HEIGHT)
        {
            *row = (uint8_t)(d >> 1);
            return ab;
        }
    }
    return 0;
}

/* 1 if the jet at x = px would touch a bank or island (checks every
 * double-scanline of the jet, stricter than the collision code). */
static uint8_t jet_hits_banks(const GameState *g, uint8_t px)
{
    uint16_t wy;
    uint16_t top;
    uint8_t row;
    const ActiveBlock *ab;

    wy = (uint16_t)(g->world_y + JET_WY_OFS);
    top = (uint16_t)(wy + JET_HEIGHT - 1);
    for (; wy <= top; wy = (uint16_t)(wy + 2))
    {
        ab = block_at(g, wy, &row);
        if (ab && game_hits_playfield_row(&ab->blk, row, (uint8_t)(px + 1), (uint8_t)(px + 7)))
        {
            return 1;
        }
    }
    return 0;
}

/* Runs inside game_step_frame() right before the collision checks. */
static void guard_hook(GameState *g)
{
    uint8_t d;
    uint8_t x;
    uint8_t a;
    uint8_t b;
    uint8_t a_ok;
    uint8_t b_ok;

    if (CHEAT(g, CHEAT_INF_FUEL) && g->fuel_hi != 0xFF)
    {
        g->fuel_hi = 0xFF;
        g->fuel_lo = 0xFF;
        g->hud_dirty |= HUD_DIRTY_FUEL;
    }

    if (!(cheats_flags & DBG_BANK_GUARD))
    {
        return;
    }
    x = g->player_x;
    if (!jet_hits_banks(g, x))
    {
        return;
    }
    /* Push the jet to the nearest free x, trying the river centre side first
     * (at an island fork the centre is blocked and the other side wins). */
    for (d = 1; d <= CFG_BANK_GUARD_RANGE; d++)
    {
        a_ok = (uint8_t)(x + d <= JET_MAX_X);
        b_ok = (uint8_t)(x >= d);
        a = (uint8_t)(x + d);
        b = (uint8_t)(x - d);
        if (x > JET_CENTRE_X)
        {
            a_ok = (uint8_t)(x >= d);
            b_ok = (uint8_t)(x + d <= JET_MAX_X);
            a = (uint8_t)(x - d);
            b = (uint8_t)(x + d);
        }
        if (a_ok && !jet_hits_banks(g, a))
        {
            g->player_x = a;
            return;
        }
        if (b_ok && !jet_hits_banks(g, b))
        {
            g->player_x = b;
            return;
        }
    }
}

/* Free water span [*x0, *x1) of block b at row y. At an island the side
 * nearest to near_x is chosen. */
static void free_span(const RiverBlock *b, uint8_t y, uint8_t near_x, uint8_t *x0, uint8_t *x1)
{
    uint8_t w;
    uint8_t edge;

    w = river_row_width(b->prev_pat_id, b->cur_pat_id, y);
    if (!b->is_island)
    {
        edge = (uint8_t)((4 + w) << 2);
        if (edge > 76)
        {
            edge = 76;
        }
        *x0 = edge;
        *x1 = (uint8_t)(160 - edge);
        return;
    }
    *x0 = 16;
    *x1 = 144;
    if (w > 0)
    {
        if (near_x < 80)
        {
            *x1 = (uint8_t)(80 - (w << 2));
        }
        else
        {
            *x0 = (uint8_t)(80 + (w << 2));
        }
    }
}

/* x the autopilot flies to: middle of the free water ahead, or a fuel depot
 * in that water when the tank is low. */
static uint8_t autopilot_target(const GameState *g)
{
    uint8_t centre;
    uint8_t row;
    uint8_t x0;
    uint8_t x1;
    uint8_t target;
    uint8_t i;
    uint8_t fx;
    uint16_t jet_wy;
    uint16_t look_wy;
    const ActiveBlock *ab;

    centre = (uint8_t)(g->player_x + 4);
    jet_wy = (uint16_t)(g->world_y + JET_WY_OFS);
    look_wy = (uint16_t)(jet_wy + JET_HEIGHT + CFG_AUTOPILOT_LOOKAHEAD);
    ab = block_at(g, look_wy, &row);
    if (!ab)
    {
        return JET_CENTRE_X + 4;
    }
    free_span(&ab->blk, row, centre, &x0, &x1);
    target = (uint8_t)((uint8_t)(x0 + x1) >> 1);

    if (!CHEAT(g, CHEAT_INF_FUEL) && g->fuel_hi < CFG_AUTOPILOT_FUEL_SEEK)
    {
        for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
        {
            ab = &g->slots[i];
            fx = (uint8_t)(ab->blk.obj_x + 4);
            if (ab->active && ab->blk.obj_type == OBJ_FUEL &&
                (uint16_t)(ab->world_y_bot + 26) >= jet_wy && fx > x0 + 4 && fx + 4 < x1)
            {
                target = fx;
                break;
            }
        }
    }
    return target;
}

/* Nearest enemy / bridge ahead in the jet's path (within CFG_AUTOPILOT_DODGE
 * scanlines). Without god mode the autopilot slows down and side-steps it
 * (bridges are shot). Returns 0 = none, 1 = slow down, 2 = also steer to
 * *dodge_x (jet centre x). */
static uint8_t autopilot_threat(const GameState *g, uint8_t *dodge_x)
{
    uint8_t i;
    uint8_t t;
    uint8_t ex0;
    uint8_t ex1;
    uint8_t jx0;
    uint8_t jx1;
    uint8_t row;
    uint8_t x0;
    uint8_t x1;
    uint8_t lx;
    uint8_t rx;
    uint8_t centre;
    uint16_t jet_wy;
    uint16_t ent_bot;
    const ActiveBlock *ab;
    const ActiveBlock *here;

    jet_wy = (uint16_t)(g->world_y + JET_WY_OFS);
    centre = (uint8_t)(g->player_x + 4);
    jx0 = (uint8_t)(g->player_x);
    jx1 = (uint8_t)(g->player_x + 8);
    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        ab = &g->slots[i];
        t = ab->blk.obj_type;
        if (!ab->active || t < OBJ_PLANE || t == OBJ_HOUSE || t == OBJ_FUEL)
        {
            continue;
        }
        ent_bot = (uint16_t)(ab->world_y_bot + 4);
        if ((uint16_t)(ent_bot + 24) < jet_wy || ent_bot > (uint16_t)(jet_wy + JET_HEIGHT + CFG_AUTOPILOT_DODGE))
        {
            continue;
        }
        if (t == OBJ_BRIDGE)
        {
            return 1;
        }
        ex0 = ab->blk.obj_x;
        ex1 = (uint8_t)(ex0 + (ab->blk.obj_size << 3));
        if ((uint8_t)(ex1 + 4) < jx0 || ex0 > (uint8_t)(jx1 + 4))
        {
            continue;
        }
        /* free water at the enemy's height decides the side */
        here = block_at(g, ent_bot, &row);
        if (!here)
        {
            return 1;
        }
        free_span(&here->blk, row, centre, &x0, &x1);
        lx = (uint8_t)(ex0 > 10 ? ex0 - 10 : 0);
        rx = (uint8_t)(ex1 + 10);
        if (lx >= (uint8_t)(x0 + 5) && (centre <= rx || rx + 5 > x1))
        {
            *dodge_x = lx;
            return 2;
        }
        if (rx + 5 <= x1)
        {
            *dodge_x = rx;
            return 2;
        }
        return 1;
    }
    return 0;
}

static uint8_t autopilot(GameState *g)
{
    uint8_t centre;
    uint8_t target;
    uint8_t keys = J_A; /* holding fire relaunches the missile as soon as it is free */
    uint8_t threat = 0;

    if (g->attract || g->game_mode == MODE_GAME_OVER)
    {
        /* press START every 64 frames (pressed() needs a release in between) */
        return (uint8_t)((g->frame_cnt & 0x20) ? J_START : 0);
    }
    if (g->game_mode == MODE_INTRO_SCROLL)
    {
        return J_A; /* take off */
    }
    if (g->game_mode != MODE_RUNNING)
    {
        return 0;
    }
    centre = (uint8_t)(g->player_x + 4);
    target = autopilot_target(g);
    if (!CHEAT(g, CHEAT_GOD))
    {
        threat = autopilot_threat(g, &target);
    }
    if (threat)
    {
        keys |= J_DOWN; /* slow down: more time to shoot or dodge */
    }
    if (target > (uint8_t)(centre + 1))
    {
        keys |= J_RIGHT;
    }
    else if ((uint8_t)(target + 1) < centre)
    {
        keys |= J_LEFT;
    }
    return keys;
}

void cheats_init(GameState *g)
{
    g->cheats = CFG_DEBUG_BOOT_CHEATS;
    g->pre_collision_hook = guard_hook;
    cheats_flags = 0;
    cheats_slowmo = SLOWMO_OFF;
    slow_cnt = 0;
}

uint8_t cheats_input(GameState *g, uint8_t joy)
{
    uint8_t ap;

    joy = (uint8_t)(joy & (uint8_t)~J_SELECT);
    if (!(cheats_flags & DBG_AUTOPILOT))
    {
        return joy;
    }
    ap = autopilot(g);
    if (joy & (J_LEFT | J_RIGHT))
    {
        ap = (uint8_t)(ap & (uint8_t)~(J_LEFT | J_RIGHT)); /* player steers */
    }
    return (uint8_t)(joy | ap);
}

uint8_t cheats_step_due(void)
{
    slow_cnt++;
    return (uint8_t)((slow_cnt & (uint8_t)((1U << cheats_slowmo) - 1U)) == 0);
}

void cheats_warp(GameState *g, uint8_t level)
{
    RiverGenState s;
    RiverBlock b;
    uint16_t guard;

    if (level < 1 || level > 48)
    {
        return;
    }
    if (g->attract || g->game_mode == MODE_GAME_OVER)
    {
        game_init(g);
    }
    /* Replay the generator from the seed until the section of that level
     * starts: save_section() leaves the random state of its first block in
     * random_*_save, exactly as if the player had flown there. */
    river_gen_init_new_game(&s);
    for (guard = 0; s.level != level && guard < 2000U; guard++)
    {
        river_gen_next_block(&s, &b);
    }
    g->gen.level = s.level;
    g->gen.random_lo_save = s.random_lo_save;
    g->gen.random_hi_save = s.random_hi_save;
    g->gen.random_lo_save2 = s.random_lo_save2;
    g->gen.random_hi_save2 = s.random_hi_save2;
    g->initial_spawn = 1; /* the warp does not cost a jet */
    g->attract = 0;
    game_respawn(g);
}

uint8_t cheats_watch_on(const GameState *g)
{
    return (uint8_t)((g->cheats & WATCH_CHEATS) == WATCH_CHEATS &&
                     (cheats_flags & WATCH_FLAGS) == WATCH_FLAGS);
}

void cheats_set_watch(GameState *g, uint8_t on)
{
    if (on)
    {
        g->cheats |= WATCH_CHEATS;
        cheats_flags |= WATCH_FLAGS;
    }
    else
    {
        g->cheats = (uint8_t)(g->cheats & (uint8_t)~WATCH_CHEATS);
        cheats_flags = (uint8_t)(cheats_flags & (uint8_t)~WATCH_FLAGS);
    }
}

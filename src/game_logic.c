/* src/game_logic.c
 *
 * Hardware-independent 60 Hz simulation step: jet physics, fuel, missiles,
 * enemy patrol, collisions, scoring, 2-player alternation and sound events.
 * No GBDK dependencies (compiled on the host by test/test_runner.c).
 *
 * C89 / SDCC style: declarations at the top of each block, no inline.
 */
#include "game_logic.h"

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

/* 0 = exact Atari 2600 8-frame horizontal ramp-up; 1 = crisp GB D-pad (config.h) */
#define CRISP_GB_CONTROLS CFG_CRISP_CONTROLS

/* Fuel needle has 32 positions (fuel_hi >> 3), see main.c prepare_fuel_gauge_needle() */
#define FUEL_NEEDLE_SHIFT 3

#define LAUNCH_KEYS (J_LEFT | J_RIGHT | J_UP | J_DOWN | J_A | J_B)

static uint8_t next_random8(uint8_t r)
{
    uint8_t a = (uint8_t)((r << 3) ^ r);
    uint8_t c = (uint8_t)((a >> 7) & 1);
    r = (uint8_t)((r << 1) | c);
    return r ? r : 1;
}

static uint8_t score_tens_for_obj(uint8_t obj_type)
{
    switch (obj_type)
    {
    case OBJ_PLANE:
        return CFG_SCORE_PLANE; /* 100 */
    case OBJ_HELI0:
    case OBJ_HELI1:
        return CFG_SCORE_HELI; /*  60 */
    case OBJ_SHIP:
        return CFG_SCORE_SHIP; /*  30 */
    case OBJ_BRIDGE:
        return CFG_SCORE_BRIDGE; /* 500 */
    case OBJ_FUEL:
        return CFG_SCORE_FUEL; /*  80 */
    default:
        return 0;
    }
}

/* Atari MaxOut: more than 999,990 points shows "!!!!!!" and ends the game. */
static void max_out(GameState *g)
{
    uint8_t i;

    for (i = 0; i < 6; i++)
    {
        g->score_digits[i] = SCORE_DIGIT_BANG;
    }
    g->maxed_out = 1;
    g->lives = 0;
    g->missile_active = 0;
    g->players[g->cur_player].out = 1;
    g->game_mode = MODE_GAME_OVER;
    g->hud_dirty |= HUD_DIRTY_SCORE | HUD_DIRTY_LIVES | HUD_DIRTY_PLAYER;
}

static void add_score_tens(GameState *g, uint8_t tens)
{
    uint8_t carry;
    uint8_t sum;
    int8_t idx;

    if (tens == 0 || g->maxed_out)
    {
        return;
    }
    carry = tens;
    for (idx = 4; idx >= 0 && carry > 0; idx--)
    {
        sum = (uint8_t)(g->score_digits[idx] + carry);
        carry = 0;
        while (sum >= 10)
        {
            sum = (uint8_t)(sum - 10);
            carry++;
        }
        g->score_digits[idx] = sum;
        /* Carry out of 1,000s (idx==2) into 10,000s awards a bonus life */
        if (idx == 2 && carry > 0)
        {
            if (g->lives < CFG_MAX_LIVES)
            {
                g->lives++;
                g->hud_dirty |= HUD_DIRTY_LIVES;
                g->sfx_events |= SFX_BONUS_LIFE;
            }
        }
    }
    g->hud_dirty |= HUD_DIRTY_SCORE;
    if (carry > 0)
    {
        max_out(g);
    }
}

/* Check if horizontal interval [x0, x1) touches riverbank or island at double-scanline y (0..15) */
uint8_t game_hits_playfield_row(const RiverBlock *b, uint8_t y, uint8_t x0, uint8_t x1)
{
    uint8_t w;
    uint8_t left_end;
    uint8_t right_start;
    uint8_t isl_l;
    uint8_t isl_r;

    w = river_row_width(b->prev_pat_id, b->cur_pat_id, y);
    if (!b->is_island)
    {
        left_end = (uint8_t)((4 + w) << 2);
        right_start = (uint8_t)(160 - left_end);
        return (uint8_t)(x0 < left_end || x1 > right_start);
    }
    if (x0 < 16 || x1 > 144)
    {
        return 1;
    }
    if (w > 0)
    {
        isl_l = (uint8_t)(80 - (w << 2));
        isl_r = (uint8_t)(80 + (w << 2));
        if (x1 > isl_l && x0 < isl_r)
        {
            return 1;
        }
    }
    return 0;
}

static uint8_t obj_height(uint8_t obj_type)
{
    switch (obj_type)
    {
    case OBJ_FUEL:
        return 22;
    case OBJ_HOUSE:
        return 16;
    case OBJ_BRIDGE:
        return 24;
    default:
        return 8;
    }
}

static uint8_t obj_width(const RiverBlock *b)
{
    return (uint8_t)(b->obj_size << 3);
}

static void push_block_slot(GameState *g, const RiverBlock *blk, uint16_t wy_bot)
{
    uint8_t i;
    ActiveBlock *end;

    for (i = 0; i < NUM_ACTIVE_BLOCKS - 1; i++)
    {
        g->slots[i] = g->slots[i + 1];
    }
    end = &g->slots[NUM_ACTIVE_BLOCKS - 1];
    end->blk = *blk;
    end->world_y_bot = wy_bot;
    end->moving = 0;
    end->patrol_guard = 0;
    end->active = 1;

    g->new_block = *blk;
    g->new_block_wy = wy_bot;
    g->new_block_pending = 1;
}

/* Keeps world_y inside 16 bits during marathon runs (no 32-bit math on SM83). */
static void rebase_world(GameState *g)
{
    uint8_t i;

    g->world_y = (uint16_t)(g->world_y - WORLD_Y_REBASE_BY);
    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        g->slots[i].world_y_bot = (uint16_t)(g->slots[i].world_y_bot - WORLD_Y_REBASE_BY);
    }
    g->destroyed_bridge_wy = (uint16_t)(g->destroyed_bridge_wy - WORLD_Y_REBASE_BY);
    g->new_block_wy = (uint16_t)(g->new_block_wy - WORLD_Y_REBASE_BY);
}

static void setup_section_spawn(GameState *g)
{
    RiverBlock base;
    uint8_t i;

    river_gen_restart_section(&g->gen);

    g->world_y = 0;
    g->pos_y_lo = 0;
    g->player_x = CFG_JET_START_X;
    g->dx_speed = 0;
    g->speed_x = 0;
    g->speed_y = 254;
    g->jet_reflect = 0;
    g->jet_tilted = 0;
    g->missile_active = 0;
    g->fuel_hi = 0xFF;
    g->fuel_lo = 0xFF;
    g->new_block_pending = 0;
    g->bridge_destroyed_flag = 0;
    g->destroyed_bridge_wy = 0;
    g->bridge_flash = 0;
    g->refueling = 0;
    g->hud_dirty = HUD_DIRTY_ALL;

    base.prev_pat_id = 12;
    base.cur_pat_id = 12;
    base.is_island = 0;
    base.is_bright_green = (uint8_t)(g->gen.level & 1);
    base.obj_dir = 0;

    /* The starting road is drawn with bridge tiles but carries NO collidable
     * OBJ_BRIDGE entity: the jet sits on it after the scroll-in, and an active
     * bridge object made the jet explode on the first frame after take-off. */
    base.obj_type = OBJ_NONE;
    base.obj_x = 0;
    base.obj_size = 1;
    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        base.is_road = (uint8_t)((i == NUM_ACTIVE_BLOCKS - 1) ? 1 : 0);
        g->slots[i].blk = base;
        g->slots[i].world_y_bot = (uint16_t)((uint16_t)i * BLOCK_HEIGHT);
        g->slots[i].moving = 0;
        g->slots[i].patrol_guard = 0;
        g->slots[i].active = 1;
    }
    g->full_redraw_needed = 1;
    g->game_mode = MODE_SCROLL_IN;
}

static void save_player(GameState *g, uint8_t idx)
{
    PlayerState *p = &g->players[idx];
    uint8_t i;

    p->level = g->gen.level;
    p->random_lo_save = g->gen.random_lo_save;
    p->random_hi_save = g->gen.random_hi_save;
    p->random_lo_save2 = g->gen.random_lo_save2;
    p->random_hi_save2 = g->gen.random_hi_save2;
    p->lives = g->lives;
    p->initial_spawn = g->initial_spawn;
    for (i = 0; i < 6; i++)
    {
        p->score_digits[i] = g->score_digits[i];
    }
}

static void load_player(GameState *g, uint8_t idx)
{
    const PlayerState *p = &g->players[idx];
    uint8_t i;

    g->cur_player = idx;
    g->gen.level = p->level;
    g->gen.random_lo_save = p->random_lo_save;
    g->gen.random_hi_save = p->random_hi_save;
    g->gen.random_lo_save2 = p->random_lo_save2;
    g->gen.random_hi_save2 = p->random_hi_save2;
    g->lives = p->lives;
    g->initial_spawn = p->initial_spawn;
    for (i = 0; i < 6; i++)
    {
        g->score_digits[i] = p->score_digits[i];
    }
    g->hud_dirty |= HUD_DIRTY_ALL;
}

void game_init(GameState *g)
{
    uint8_t i;
    uint8_t k;
    PlayerState *p;

    if (g->num_players < 1 || g->num_players > MAX_PLAYERS)
    {
        g->num_players = 1;
    }
    river_gen_init_new_game(&g->gen);
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        p = &g->players[i];
        p->level = g->gen.level;
        p->random_lo_save = g->gen.random_lo_save;
        p->random_hi_save = g->gen.random_hi_save;
        p->random_lo_save2 = g->gen.random_lo_save2;
        p->random_hi_save2 = g->gen.random_hi_save2;
        p->lives = CFG_START_LIVES;
        p->initial_spawn = 1;
        p->out = (uint8_t)((i < g->num_players) ? 0 : 1);
        for (k = 0; k < 6; k++)
        {
            p->score_digits[k] = 0;
        }
    }
    load_player(g, 0);
    g->frame_cnt = 0xFF;
    g->rng8 = 1;
    g->guided_missile = CFG_GUIDED_MISSILE; /* Novice/Guided default, SELECT toggles */
    g->bridge_flash = 0;
    g->bridge_destroyed_flag = 0;
    g->maxed_out = 0;
    g->attract = 0;
    g->sfx_events = 0;
    setup_section_spawn(g);
}

void game_respawn(GameState *g)
{
    setup_section_spawn(g);
}

void game_boot(GameState *g)
{
    g->num_players = 1;
    game_init(g);
    g->attract = 1;
}

static void trigger_player_death(GameState *g)
{
    river_gen_on_player_crash(
        &g->gen,
        g->slots[0].blk.is_bright_green,
        g->slots[NUM_ACTIVE_BLOCKS - 1].blk.is_bright_green,
        g->slots[NUM_ACTIVE_BLOCKS - 1].blk.is_road);
    g->missile_active = 0;
    g->refueling = 0;
    g->sfx_events |= SFX_JET_CRASH;
    g->game_mode = MODE_EXPLODING;
}

/* Called when the 96-frame explosion has finished (Atari SwapPlayers). */
static void finish_explosion(GameState *g)
{
    uint8_t cur = g->cur_player;
    uint8_t next = cur;
    uint8_t other;

    if (g->lives == 0 && !CHEAT(g, CHEAT_INF_LIVES)) /* DEBUG HOOK */
    {
        g->players[cur].out = 1;
    }
    save_player(g, cur);

    if (g->num_players == 2)
    {
        other = (uint8_t)(cur ^ 1);
        if (!g->players[other].out)
        {
            next = other;
        }
    }
    if (g->players[next].out)
    {
        g->game_mode = MODE_GAME_OVER;
        g->hud_dirty |= HUD_DIRTY_PLAYER;
        return;
    }
    if (next != cur)
    {
        load_player(g, next);
    }
    setup_section_spawn(g);
}

static void advance_scroll(GameState *g)
{
    uint8_t iter;
    uint8_t step;
    uint16_t sum;
    uint16_t top_wy;
    RiverBlock nb;

    for (iter = 0; iter < 2; iter++)
    {
        step = 0;
        if (g->speed_y >= 0xFE)
        {
            step = 1;
        }
        else
        {
            sum = (uint16_t)((uint16_t)g->pos_y_lo + g->speed_y);
            g->pos_y_lo = (uint8_t)sum;
            if (sum > 0xFF)
            {
                step = 1;
            }
        }
        if (step)
        {
            g->world_y++;
            if (g->world_y >= WORLD_Y_REBASE_AT)
            {
                rebase_world(g);
            }
            top_wy = (uint16_t)(g->slots[NUM_ACTIVE_BLOCKS - 1].world_y_bot + BLOCK_HEIGHT);
            if ((uint16_t)(g->world_y + VIEWPORT_HEIGHT + 24) >= top_wy)
            {
                river_gen_next_block(&g->gen, &nb);
                push_block_slot(g, &nb, top_wy);
            }
        }
    }
}

static void update_enemies(GameState *g)
{
    uint8_t pick;
    uint8_t i;
    uint8_t t;
    uint8_t w_px;
    uint8_t hit_pf;
    ActiveBlock *ab;

    g->rng8 = next_random8(g->rng8);
    if ((g->frame_cnt & 0x0F) == 0)
    {
        pick = (uint8_t)(g->rng8 & 0x07);
        if (pick >= 5)
        {
            pick = (uint8_t)(pick - 5);
        }
        g->slots[pick].moving = 1;
    }

    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        ab = &g->slots[i];
        if (!ab->active)
        {
            continue;
        }

        t = ab->blk.obj_type;
        if (t >= OBJ_EXPLOSION1 && t <= OBJ_EXPLOSION3)
        {
            if ((g->frame_cnt & 0x0F) == 0)
            {
                ab->blk.obj_type = (t == OBJ_EXPLOSION3) ? OBJ_NONE : (uint8_t)(t + 1);
            }
            continue;
        }
        if (t == OBJ_HELI0 || t == OBJ_HELI1)
        {
            if ((g->frame_cnt & 0x01) == 0)
            {
                ab->blk.obj_type = (t == OBJ_HELI0) ? OBJ_HELI1 : OBJ_HELI0;
            }
        }

        if (g->game_mode != MODE_RUNNING || CHEAT(g, CHEAT_FREEZE)) /* DEBUG HOOK */
        {
            continue;
        }
        if ((g->gen.level >> 1) == 0)
        {
            continue;
        }

        if (t == OBJ_PLANE)
        {
            if (ab->blk.obj_dir == 0)
            {
                ab->blk.obj_x++;
                if (ab->blk.obj_x >= 160)
                {
                    ab->blk.obj_x = 0;
                }
            }
            else
            {
                if (ab->blk.obj_x == 0)
                {
                    ab->blk.obj_x = 159;
                }
                else
                {
                    ab->blk.obj_x--;
                }
            }
            continue;
        }

        if (t != OBJ_SHIP && t != OBJ_HELI0 && t != OBJ_HELI1)
        {
            continue;
        }
        if (g->frame_cnt & 0x01)
        {
            continue;
        }
        if (!ab->moving)
        {
            continue;
        }

        w_px = obj_width(&ab->blk);
        hit_pf = game_hits_playfield_row(&ab->blk, 4, ab->blk.obj_x, (uint8_t)(ab->blk.obj_x + w_px));
        if (hit_pf)
        {
            if (!ab->patrol_guard)
            {
                ab->blk.obj_dir ^= 1;
                ab->patrol_guard = 1;
            }
        }
        else
        {
            ab->patrol_guard = 0;
        }

        if (ab->blk.obj_dir == 0)
        {
            if (ab->blk.obj_x < 159)
            {
                ab->blk.obj_x++;
            }
        }
        else
        {
            if (ab->blk.obj_x > 0)
            {
                ab->blk.obj_x--;
            }
        }
    }
}

static uint8_t pressed(uint8_t joy, uint8_t prev_joy, uint8_t mask)
{
    return (uint8_t)((joy & mask) && !(prev_joy & mask));
}

static void update_jet_physics(GameState *g, uint8_t joy)
{
    uint8_t left = (uint8_t)((joy & J_LEFT) ? 1 : 0);
    uint8_t right = (uint8_t)((joy & J_RIGHT) ? 1 : 0);
    uint8_t saturated;
    uint16_t sum;

    if (!left && !right)
    {
        g->dx_speed = 0;
        g->speed_x = 0;
        g->jet_tilted = 0;
    }
    else
    {
        saturated = 0;
#if CRISP_GB_CONTROLS
        if (g->dx_speed == 0)
        {
            g->dx_speed = 96;
            g->speed_x = 0xFF;
        }
        else if (g->dx_speed <= 239)
        {
            g->dx_speed = (uint8_t)(g->dx_speed + 16);
        }
        else
        {
            saturated = 1;
        }
#else
        if (g->dx_speed <= 247)
        {
            g->dx_speed = (uint8_t)(g->dx_speed + 8);
        }
        else
        {
            saturated = 1;
        }
#endif
        g->jet_tilted = 1;
        if (!right)
        {
            g->jet_reflect = 1;
            if (saturated)
            {
                if (g->player_x > 0)
                {
                    g->player_x--;
                }
            }
            else
            {
                if (g->speed_x < g->dx_speed && g->player_x > 0)
                {
                    g->player_x--;
                }
                g->speed_x = (uint8_t)(g->speed_x - g->dx_speed);
            }
        }
        else
        {
            g->jet_reflect = 0;
            if (saturated)
            {
                if (g->player_x < 152)
                {
                    g->player_x++;
                }
            }
            else
            {
                sum = (uint16_t)((uint16_t)g->speed_x + g->dx_speed);
                if (sum > 0xFF && g->player_x < 152)
                {
                    g->player_x++;
                }
                g->speed_x = (uint8_t)sum;
            }
        }
    }

    if (joy & J_UP)
    {
        if (g->speed_y <= CFG_SPEED_MAX - CFG_SPEED_STEP)
        {
            g->speed_y = (uint8_t)(g->speed_y + CFG_SPEED_STEP);
        }
    }
    else if (joy & J_DOWN)
    {
        if (g->speed_y >= CFG_SPEED_MIN + CFG_SPEED_STEP)
        {
            g->speed_y = (uint8_t)(g->speed_y - CFG_SPEED_STEP);
        }
    }
    else
    {
        if (g->speed_y < CFG_SPEED_CRUISE)
        {
            g->speed_y = (uint8_t)(g->speed_y + CFG_SPEED_STEP);
        }
        else if (g->speed_y > CFG_SPEED_CRUISE)
        {
            g->speed_y = (uint8_t)(g->speed_y - CFG_SPEED_STEP);
        }
    }
}

static void update_missile(GameState *g, uint8_t joy)
{
    uint8_t step = CFG_MISSILE_SPEED;

    if (CHEAT(g, CHEAT_RAPID_FIRE)) /* DEBUG HOOK */
    {
        step = CFG_RAPID_MISSILE_SPEED;
    }
    if (g->missile_active)
    {
        if (g->missile_y < step)
        {
            g->missile_active = 0;
        }
        else
        {
            g->missile_y = (uint8_t)(g->missile_y - step);
            if (g->guided_missile)
            {
                g->missile_x = (uint8_t)(g->player_x + 4);
            }
        }
    }
    else if (joy & (J_A | J_B))
    {
        g->missile_active = 1;
        g->missile_x = (uint8_t)(g->player_x + 4);
        g->missile_y = (uint8_t)(JET_SCREEN_Y - 4);
        g->sfx_events |= SFX_FIRE;
    }
}

/* An enemy, fuel depot or bridge in slot ab (bottom b_bot) explodes: score,
 * sound, bridge flash. Used by missile hits and by god-mode ramming. */
static void destroy_entity(GameState *g, ActiveBlock *ab, uint16_t b_bot)
{
    uint8_t t = ab->blk.obj_type;

    if (t == OBJ_BRIDGE)
    {
        g->bridge_flash = CFG_BRIDGE_FLASH_FRAMES;
        g->gen.section_end++;
        g->bridge_destroyed_flag = 1;
        g->destroyed_bridge_wy = b_bot;
        g->sfx_events |= SFX_BRIDGE_HIT;
    }
    else
    {
        g->sfx_events |= SFX_ENEMY_HIT;
    }
    ab->blk.obj_type = OBJ_EXPLOSION1;
    add_score_tens(g, score_tens_for_obj(t));
}

/* Returns 1 if the jet died this frame. */
static uint8_t check_collisions(GameState *g, uint8_t old_fuel_bin)
{
    uint16_t jet_wy_bot;
    uint16_t jet_wy_top;
    uint8_t jet_x0;
    uint8_t jet_x1;
    uint16_t mis_wy;
    uint8_t i;
    ActiveBlock *ab;
    uint16_t b_bot;
    uint16_t b_top;
    uint16_t ov_bot;
    uint16_t ov_top;
    uint8_t dy0;
    uint8_t dy1;
    uint8_t dym;
    uint8_t t;
    uint16_t ent_bot;
    uint16_t ent_top;
    uint8_t ex0;
    uint8_t ex1;
    uint8_t mdy;
    uint8_t jet_in_blk;
    uint8_t mis_in_blk;

    jet_wy_bot = (uint16_t)(g->world_y + (uint16_t)(VIEWPORT_HEIGHT - 1 - JET_SCREEN_Y));
    jet_wy_top = (uint16_t)(jet_wy_bot + JET_HEIGHT - 1);
    jet_x0 = (uint8_t)(g->player_x + 1);
    jet_x1 = (uint8_t)(g->player_x + 7);
    mis_wy = g->missile_active ? (uint16_t)(g->world_y + (uint16_t)(VIEWPORT_HEIGHT - 1 - g->missile_y)) : 0;

    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        ab = &g->slots[i];
        if (!ab->active)
        {
            continue;
        }
        b_bot = ab->world_y_bot;
        b_top = (uint16_t)(b_bot + BLOCK_HEIGHT - 1);

        /* Performance: entities live inside their block (b_bot+4 .. b_bot+28),
         * so a block the jet does not overlap and the missile is not in can
         * produce no collision at all. Skips 3-4 of the 6 blocks per frame. */
        jet_in_blk = (uint8_t)(jet_wy_top >= b_bot && jet_wy_bot <= b_top);
        mis_in_blk = (uint8_t)(g->missile_active && mis_wy >= b_bot && mis_wy <= b_top);
        if (!jet_in_blk && !mis_in_blk)
        {
            continue;
        }

        /* Jet vs. playfield */
        if (jet_in_blk)
        {
            ov_bot = (jet_wy_bot > b_bot) ? jet_wy_bot : b_bot;
            ov_top = (jet_wy_top < b_top) ? jet_wy_top : b_top;
            dy0 = (uint8_t)((uint8_t)(ov_bot - b_bot) >> 1);
            dy1 = (uint8_t)((uint8_t)(ov_top - b_bot) >> 1);
            dym = (uint8_t)((dy0 + dy1) >> 1);
            if (!CHEAT(g, CHEAT_GOD) && /* DEBUG HOOK: god mode flies through banks */
                (game_hits_playfield_row(&ab->blk, dy0, jet_x0, jet_x1) ||
                 game_hits_playfield_row(&ab->blk, dym, jet_x0, jet_x1) ||
                 game_hits_playfield_row(&ab->blk, dy1, jet_x0, jet_x1)))
            {
                trigger_player_death(g);
                return 1;
            }
        }

        /* Missile vs. entities & playfield */
        if (mis_in_blk)
        {
            t = ab->blk.obj_type;
            if (t >= OBJ_PLANE && t != OBJ_HOUSE)
            {
                ent_bot = (uint16_t)(b_bot + 4);
                ent_top = (uint16_t)(ent_bot + obj_height(t));
                ex0 = ab->blk.obj_x;
                ex1 = (uint8_t)(ex0 + obj_width(&ab->blk));
                if ((uint16_t)(mis_wy + 6) >= ent_bot && mis_wy <= ent_top &&
                    (uint8_t)(g->missile_x + 2) >= ex0 && g->missile_x <= ex1)
                {
                    g->missile_active = 0;
                    destroy_entity(g, ab, b_bot);
                    if (g->maxed_out)
                    {
                        return 0;
                    }
                    continue;
                }
            }
            mdy = (uint8_t)((uint8_t)(mis_wy - b_bot) >> 1);
            if (game_hits_playfield_row(&ab->blk, mdy, g->missile_x, (uint8_t)(g->missile_x + 2)))
            {
                g->missile_active = 0;
            }
        }

        /* Jet vs. entities */
        t = ab->blk.obj_type;
        if (jet_in_blk && t >= OBJ_PLANE && t != OBJ_HOUSE)
        {
            ent_bot = (uint16_t)(b_bot + 4);
            ent_top = (uint16_t)(ent_bot + obj_height(t));
            ex0 = ab->blk.obj_x;
            ex1 = (uint8_t)(ex0 + obj_width(&ab->blk));
            if (jet_wy_top >= ent_bot && jet_wy_bot <= ent_top &&
                jet_x1 >= ex0 && jet_x0 <= ex1)
            {
                if (t == OBJ_FUEL)
                {
                    if (g->fuel_hi >= 256 - CFG_REFUEL_STEP)
                    {
                        g->fuel_hi = 0xFF;
                        g->fuel_lo = 0xFF;
                    }
                    else
                    {
                        g->fuel_hi = (uint8_t)(g->fuel_hi + CFG_REFUEL_STEP);
                    }
                    g->refueling = 1;
                    g->sfx_events |= SFX_REFUEL;
                    if ((uint8_t)(g->fuel_hi >> FUEL_NEEDLE_SHIFT) != old_fuel_bin)
                    {
                        g->hud_dirty |= HUD_DIRTY_FUEL;
                    }
                }
                else if (CHEAT(g, CHEAT_GOD)) /* DEBUG HOOK: ramming destroys the object */
                {
                    destroy_entity(g, ab, b_bot);
                    if (g->maxed_out)
                    {
                        return 0;
                    }
                }
                else
                {
                    if (t == OBJ_BRIDGE)
                    {
                        g->gen.section_end++;
                        g->bridge_destroyed_flag = 1;
                        g->destroyed_bridge_wy = b_bot;
                    }
                    ab->blk.obj_type = OBJ_EXPLOSION2;
                    trigger_player_death(g);
                    return 1;
                }
            }
        }
    }
    return 0;
}

void game_step_frame(GameState *g, uint8_t joy, uint8_t prev_joy)
{
    uint8_t old_fuel_bin;

    g->frame_cnt--;
    g->bridge_destroyed_flag = 0;
    g->sfx_events = 0;
    g->refueling = 0;
    if (g->bridge_flash > 0)
    {
        g->bridge_flash--;
    }

    update_enemies(g);

    if (g->game_mode == MODE_GAME_OVER)
    {
        if (pressed(joy, prev_joy, J_SELECT))
        {
            g->num_players = (uint8_t)((g->num_players == 1) ? 2 : 1);
            g->hud_dirty |= HUD_DIRTY_PLAYER;
        }
        if (pressed(joy, prev_joy, J_START))
        {
            game_init(g);
        }
        return;
    }

    if (g->game_mode == MODE_INTRO_SCROLL)
    {
        if (g->attract)
        {
            /* Title state: SELECT = 1P/2P, START = begin */
            if (pressed(joy, prev_joy, J_SELECT))
            {
                g->num_players = (uint8_t)((g->num_players == 1) ? 2 : 1);
                g->hud_dirty |= HUD_DIRTY_PLAYER;
            }
            if (pressed(joy, prev_joy, J_START))
            {
                game_init(g);
            }
            return;
        }
        if (joy & LAUNCH_KEYS)
        {
            g->speed_y = (joy & J_DOWN) ? CFG_SPEED_MIN : CFG_SPEED_CRUISE;
            g->game_mode = MODE_RUNNING;
        }
        else
        {
            return;
        }
    }

    if (g->game_mode > MODE_INTRO_SCROLL && g->game_mode <= MODE_SCROLL_IN)
    {
        if (g->game_mode == MODE_INTRO_SCROLL + 1)
        {
            if (g->initial_spawn)
            {
                g->initial_spawn = 0;
            }
            else if (!CHEAT(g, CHEAT_INF_LIVES)) /* DEBUG HOOK */
            {
                g->lives--;
                g->hud_dirty |= HUD_DIRTY_LIVES;
            }
        }
        g->game_mode--;
        advance_scroll(g);
        return;
    }

    if (g->game_mode >= 128 && g->game_mode <= MODE_EXPLODING)
    {
        g->game_mode--;
        if (g->game_mode < 128)
        {
            finish_explosion(g);
        }
        return;
    }

    if (pressed(joy, prev_joy, J_SELECT))
    {
        g->guided_missile ^= 1;
    }

    /* 1. Fuel drain */
    old_fuel_bin = (uint8_t)(g->fuel_hi >> FUEL_NEEDLE_SHIFT);
    if (CHEAT(g, CHEAT_INF_FUEL)) /* DEBUG HOOK: no fuel is burnt */
    {
    }
    else if (g->fuel_lo >= CFG_FUEL_DRAIN)
    {
        g->fuel_lo = (uint8_t)(g->fuel_lo - CFG_FUEL_DRAIN);
    }
    else if (g->fuel_hi == 0)
    {
        if (!CHEAT(g, CHEAT_GOD)) /* DEBUG HOOK: god mode glides on an empty tank */
        {
            trigger_player_death(g);
            return;
        }
    }
    else
    {
        g->fuel_hi--;
        g->fuel_lo = (uint8_t)(g->fuel_lo - CFG_FUEL_DRAIN);
    }
    if ((uint8_t)(g->fuel_hi >> FUEL_NEEDLE_SHIFT) != old_fuel_bin)
    {
        g->hud_dirty |= HUD_DIRTY_FUEL;
    }

    /* 2. Jet horizontal & vertical physics */
    update_jet_physics(g, joy);

    /* 3. Scroll river */
    advance_scroll(g);

    /* 4. Update or fire missile */
    update_missile(g, joy);

    /* 5. Collisions */
#if CFG_DEBUG
    if (g->pre_collision_hook) /* DEBUG HOOK: bank guard (src/debug/cheats.c) */
    {
        g->pre_collision_hook(g);
    }
#endif
    check_collisions(g, old_fuel_bin);
}

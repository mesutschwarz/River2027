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

/* Set to 0 for exact Atari 2600 8-frame horizontal ramp-up; 1 for crisp GB D-pad */
#define CRISP_GB_CONTROLS 1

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
        return 10; /* 100 */
    case OBJ_HELI0:
    case OBJ_HELI1:
        return 6; /*  60 */
    case OBJ_SHIP:
        return 3; /*  30 */
    case OBJ_BRIDGE:
        return 50; /* 500 */
    case OBJ_FUEL:
        return 8; /*  80 */
    default:
        return 0;
    }
}

static void add_score_tens(GameState *g, uint8_t tens)
{
    if (tens == 0)
        return;
    uint8_t carry = tens;
    for (int8_t idx = 4; idx >= 0 && carry > 0; idx--)
    {
        uint8_t sum = (uint8_t)(g->score_digits[idx] + carry);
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
            if (g->lives < 9)
            {
                g->lives++;
                g->hud_dirty |= 0x04;
            }
        }
    }
    if (carry > 0)
    {
        for (uint8_t i = 0; i < 6; i++)
            g->score_digits[i] = 9;
    }
    g->hud_dirty |= 0x01;
}

/* Check if horizontal interval [x0, x1) touches riverbank or island at double-scanline y (0..15) */
static uint8_t hits_playfield_row(const RiverBlock *b, uint8_t y, uint8_t x0, uint8_t x1)
{
    uint8_t w = river_row_width(b->prev_pat_id, b->cur_pat_id, y);
    if (!b->is_island)
    {
        uint8_t left_end = (uint8_t)((4 + w) << 2);
        uint8_t right_start = (uint8_t)(160 - left_end);
        return (x0 < left_end || x1 > right_start);
    }
    else
    {
        if (x0 < 16 || x1 > 144)
            return 1;
        if (w > 0)
        {
            uint8_t isl_l = (uint8_t)(80 - (w << 2));
            uint8_t isl_r = (uint8_t)(80 + (w << 2));
            if (x1 > isl_l && x0 < isl_r)
                return 1;
        }
        return 0;
    }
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
    for (uint8_t i = 0; i < NUM_ACTIVE_BLOCKS - 1; i++)
    {
        g->slots[i] = g->slots[i + 1];
    }
    ActiveBlock *end = &g->slots[NUM_ACTIVE_BLOCKS - 1];
    end->blk = *blk;
    end->world_y_bot = wy_bot;
    end->moving = 0;
    end->patrol_guard = 0;
    end->active = 1;

    g->new_block = *blk;
    g->new_block_wy = wy_bot;
    g->new_block_pending = 1;
}

static void setup_section_spawn(GameState *g)
{
    river_gen_restart_section(&g->gen);

    g->world_y = 0;
    g->pos_y_lo = 0;
    g->player_x = 76;
    g->dx_speed = 0;
    g->speed_x = 0;
    g->speed_y = 254;
    g->jet_reflect = 0;
    g->jet_tilted = 0;
    g->missile_active = 0;
    g->fuel_hi = 0xFF;
    g->fuel_lo = 0xFF;
    g->new_block_pending = 0;
    g->hud_dirty = 0x07;

    RiverBlock base;
    base.prev_pat_id = 12;
    base.cur_pat_id = 12;
    base.is_island = 0;
    base.is_bright_green = (uint8_t)(g->gen.level & 1);
    base.obj_type = OBJ_NONE;
    base.obj_x = 0;
    base.obj_dir = 0;
    base.obj_size = 1;

    for (uint8_t i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        base.is_road = (i == NUM_ACTIVE_BLOCKS - 1) ? 1 : 0;
        base.obj_type = base.is_road ? OBJ_BRIDGE : OBJ_NONE;
        base.obj_x = base.is_road ? 63 : 0;
        base.obj_size = base.is_road ? 4 : 1;
        g->slots[i].blk = base;
        g->slots[i].world_y_bot = (uint16_t)i * BLOCK_HEIGHT;
        g->slots[i].moving = 0;
        g->slots[i].patrol_guard = 0;
        g->slots[i].active = 1;
    }
    g->full_redraw_needed = 1;
    g->game_mode = MODE_SCROLL_IN;
}

void game_init(GameState *g)
{
    river_gen_init_new_game(&g->gen);
    g->lives = 3;
    for (uint8_t i = 0; i < 6; i++)
        g->score_digits[i] = 0;
    g->frame_cnt = 0xFF;
    g->rng8 = 1;
    g->guided_missile = 1; /* Novice/Guided default, SELECT toggles */
    g->initial_spawn = 1;
    g->bridge_flash = 0;
    g->bridge_destroyed_flag = 0;
    setup_section_spawn(g);
}

static void trigger_player_death(GameState *g)
{
    river_gen_on_player_crash(
        &g->gen,
        g->slots[0].blk.is_bright_green,
        g->slots[NUM_ACTIVE_BLOCKS - 1].blk.is_bright_green,
        g->slots[NUM_ACTIVE_BLOCKS - 1].blk.is_road);
    g->missile_active = 0;
    g->game_mode = MODE_EXPLODING;
}

static void advance_scroll(GameState *g)
{
    for (uint8_t iter = 0; iter < 2; iter++)
    {
        uint8_t step = 0;
        if (g->speed_y >= 0xFE)
        {
            step = 1;
        }
        else
        {
            uint16_t sum = (uint16_t)g->pos_y_lo + g->speed_y;
            g->pos_y_lo = (uint8_t)sum;
            if (sum > 0xFF)
                step = 1;
        }
        if (step)
        {
            g->world_y++;
            uint16_t top_wy = g->slots[NUM_ACTIVE_BLOCKS - 1].world_y_bot + BLOCK_HEIGHT;
            if (g->world_y + VIEWPORT_HEIGHT + 24 >= top_wy)
            {
                RiverBlock nb;
                river_gen_next_block(&g->gen, &nb);
                push_block_slot(g, &nb, top_wy);
            }
        }
    }
}

static void update_enemies(GameState *g)
{
    g->rng8 = next_random8(g->rng8);
    if ((g->frame_cnt & 0x0F) == 0)
    {
        uint8_t pick = (uint8_t)(g->rng8 & 0x07);
        if (pick >= 5)
            pick = (uint8_t)(pick - 5);
        g->slots[pick].moving = 1;
    }

    for (uint8_t i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        ActiveBlock *ab = &g->slots[i];
        if (!ab->active)
            continue;

        uint8_t t = ab->blk.obj_type;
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

        if (g->game_mode != MODE_RUNNING)
            continue;
        if ((g->gen.level >> 1) == 0)
            continue;

        if (t == OBJ_PLANE)
        {
            if (ab->blk.obj_dir == 0)
            {
                ab->blk.obj_x++;
                if (ab->blk.obj_x >= 160)
                    ab->blk.obj_x = 0;
            }
            else
            {
                if (ab->blk.obj_x == 0)
                    ab->blk.obj_x = 159;
                else
                    ab->blk.obj_x--;
            }
            continue;
        }

        if (t != OBJ_SHIP && t != OBJ_HELI0 && t != OBJ_HELI1)
            continue;
        if (g->frame_cnt & 0x01)
            continue;
        if (!ab->moving)
            continue;

        uint8_t w_px = obj_width(&ab->blk);
        uint8_t hit_pf = hits_playfield_row(&ab->blk, 4, ab->blk.obj_x, (uint8_t)(ab->blk.obj_x + w_px));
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
                ab->blk.obj_x++;
        }
        else
        {
            if (ab->blk.obj_x > 0)
                ab->blk.obj_x--;
        }
    }
}

void game_step_frame(GameState *g, uint8_t joy, uint8_t prev_joy)
{
    g->frame_cnt--;
    g->bridge_destroyed_flag = 0;
    if (g->bridge_flash > 0)
        g->bridge_flash--;

    update_enemies(g);

    if (g->game_mode == MODE_GAME_OVER)
    {
        if ((joy & J_START) && !(prev_joy & J_START))
        {
            game_init(g);
        }
        return;
    }

    if (g->game_mode == MODE_INTRO_SCROLL)
    {
        if (joy & (J_LEFT | J_RIGHT | J_UP | J_DOWN | J_A | J_B))
        {
            g->speed_y = (joy & J_DOWN) ? 64 : 128;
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
            else
            {
                g->lives--;
                g->hud_dirty |= 0x04;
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
            if (g->lives == 0)
            {
                g->game_mode = MODE_GAME_OVER;
            }
            else
            {
                setup_section_spawn(g);
            }
        }
        return;
    }

    if ((joy & J_SELECT) && !(prev_joy & J_SELECT))
    {
        g->guided_missile ^= 1;
    }

    /* 1. Fuel drain */
    uint8_t old_fuel_bin = (uint8_t)(g->fuel_hi >> 5);
    if (g->fuel_lo >= 0x20)
    {
        g->fuel_lo = (uint8_t)(g->fuel_lo - 0x20);
    }
    else
    {
        if (g->fuel_hi == 0)
        {
            trigger_player_death(g);
            return;
        }
        g->fuel_hi--;
        g->fuel_lo = (uint8_t)(g->fuel_lo - 0x20);
    }
    if ((uint8_t)(g->fuel_hi >> 5) != old_fuel_bin)
    {
        g->hud_dirty |= 0x02;
    }

    /* 2. Jet horizontal & vertical physics */
    uint8_t left = (joy & J_LEFT) ? 1 : 0;
    uint8_t right = (joy & J_RIGHT) ? 1 : 0;
    uint8_t up = (joy & J_UP) ? 1 : 0;
    uint8_t down = (joy & J_DOWN) ? 1 : 0;

    if (!left && !right)
    {
        g->dx_speed = 0;
        g->speed_x = 0;
        g->jet_tilted = 0;
    }
    else
    {
        uint8_t saturated = 0;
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
            g->dx_speed = (uint8_t)(g->dx_speed + 8);
        else
            saturated = 1;
#endif
        g->jet_tilted = 1;
        if (!right)
        {
            g->jet_reflect = 1;
            if (saturated)
            {
                if (g->player_x > 0)
                    g->player_x--;
            }
            else
            {
                if (g->speed_x < g->dx_speed && g->player_x > 0)
                    g->player_x--;
                g->speed_x = (uint8_t)(g->speed_x - g->dx_speed);
            }
        }
        else
        {
            g->jet_reflect = 0;
            if (saturated)
            {
                if (g->player_x < 152)
                    g->player_x++;
            }
            else
            {
                uint16_t sum = (uint16_t)g->speed_x + g->dx_speed;
                if (sum > 0xFF && g->player_x < 152)
                    g->player_x++;
                g->speed_x = (uint8_t)sum;
            }
        }
    }

    if (up)
    {
        if (g->speed_y <= 253)
            g->speed_y = (uint8_t)(g->speed_y + 2);
    }
    else if (down)
    {
        if (g->speed_y >= 65)
            g->speed_y = (uint8_t)(g->speed_y - 2);
    }
    else
    {
        if (g->speed_y < 128)
            g->speed_y = (uint8_t)(g->speed_y + 2);
        else if (g->speed_y > 128)
            g->speed_y = (uint8_t)(g->speed_y - 2);
    }

    /* 3. Scroll river */
    advance_scroll(g);

    /* 4. Update or fire missile */
    if (g->missile_active)
    {
        if (g->missile_y < 6)
        {
            g->missile_active = 0;
        }
        else
        {
            g->missile_y = (uint8_t)(g->missile_y - 6);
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
    }

    /* 5. Collisions */
    uint16_t jet_wy_bot = g->world_y + (uint16_t)(VIEWPORT_HEIGHT - 1 - JET_SCREEN_Y);
    uint16_t jet_wy_top = jet_wy_bot + JET_HEIGHT - 1;
    uint8_t jet_x0 = (uint8_t)(g->player_x + 1);
    uint8_t jet_x1 = (uint8_t)(g->player_x + 7);
    uint16_t mis_wy = g->missile_active ? (g->world_y + (uint16_t)(VIEWPORT_HEIGHT - 1 - g->missile_y)) : 0;

    for (uint8_t i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        ActiveBlock *ab = &g->slots[i];
        if (!ab->active)
            continue;
        uint16_t b_bot = ab->world_y_bot;
        uint16_t b_top = b_bot + BLOCK_HEIGHT - 1;

        if (jet_wy_top >= b_bot && jet_wy_bot <= b_top)
        {
            uint16_t ov_bot = (jet_wy_bot > b_bot) ? jet_wy_bot : b_bot;
            uint16_t ov_top = (jet_wy_top < b_top) ? jet_wy_top : b_top;
            uint8_t dy0 = (uint8_t)((uint8_t)(ov_bot - b_bot) >> 1);
            uint8_t dy1 = (uint8_t)((uint8_t)(ov_top - b_bot) >> 1);
            uint8_t dym = (uint8_t)((dy0 + dy1) >> 1);
            if (hits_playfield_row(&ab->blk, dy0, jet_x0, jet_x1) ||
                hits_playfield_row(&ab->blk, dym, jet_x0, jet_x1) ||
                hits_playfield_row(&ab->blk, dy1, jet_x0, jet_x1))
            {
                trigger_player_death(g);
                return;
            }
        }

        if (g->missile_active && mis_wy >= b_bot && mis_wy <= b_top)
        {
            uint8_t t = ab->blk.obj_type;
            if (t >= OBJ_PLANE && t != OBJ_HOUSE)
            {
                uint16_t ent_bot = b_bot + 4;
                uint16_t ent_top = ent_bot + obj_height(t);
                uint8_t ex0 = ab->blk.obj_x;
                uint8_t ex1 = (uint8_t)(ex0 + obj_width(&ab->blk));
                if (mis_wy + 6 >= ent_bot && mis_wy <= ent_top &&
                    g->missile_x + 2 >= ex0 && g->missile_x <= ex1)
                {
                    add_score_tens(g, score_tens_for_obj(t));
                    if (t == OBJ_BRIDGE)
                    {
                        g->bridge_flash = 23;
                        g->gen.section_end++;
                        g->bridge_destroyed_flag = 1;
                        g->destroyed_bridge_wy = b_bot;
                    }
                    ab->blk.obj_type = OBJ_EXPLOSION1;
                    g->missile_active = 0;
                    continue;
                }
            }
            uint8_t mdy = (uint8_t)((uint8_t)(mis_wy - b_bot) >> 1);
            if (hits_playfield_row(&ab->blk, mdy, g->missile_x, (uint8_t)(g->missile_x + 2)))
            {
                g->missile_active = 0;
            }
        }

        uint8_t t = ab->blk.obj_type;
        if (t >= OBJ_PLANE && t != OBJ_HOUSE)
        {
            uint16_t ent_bot = b_bot + 4;
            uint16_t ent_top = ent_bot + obj_height(t);
            uint8_t ex0 = ab->blk.obj_x;
            uint8_t ex1 = (uint8_t)(ex0 + obj_width(&ab->blk));
            if (jet_wy_top >= ent_bot && jet_wy_bot <= ent_top &&
                jet_x1 >= ex0 && jet_x0 <= ex1)
            {
                if (t == OBJ_FUEL)
                {
                    if (g->fuel_hi >= 254)
                    {
                        g->fuel_hi = 0xFF;
                        g->fuel_lo = 0xFF;
                    }
                    else
                    {
                        g->fuel_hi = (uint8_t)(g->fuel_hi + 2);
                    }
                    if ((uint8_t)(g->fuel_hi >> 5) != old_fuel_bin)
                    {
                        g->hud_dirty |= 0x02;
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
                    return;
                }
            }
        }
    }
}
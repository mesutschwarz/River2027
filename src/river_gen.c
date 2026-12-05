/* src/river_gen.c
 *
 * Hardware-independent port of the Atari 2600 River Raid level generator
 * (NextRandom16, SaveSection, LooseJet, .setBlockVars .. .endNewShape).
 *
 * C89 / SDCC style: all declarations at the top of a block, no inline,
 * no // comments. Behaviour is bit-identical to the Stage 4 reference
 * generator (verified by test/test_runner.c golden values).
 */
#include "config.h"
#include "river_gen.h"

static const uint8_t ENEMY_ID_TAB[8] = {
    OBJ_SHIP, OBJ_HELI0, OBJ_SHIP, OBJ_HELI0,
    OBJ_PLANE, OBJ_SHIP, OBJ_HELI0, OBJ_HELI0
};

static const uint8_t SHAPE_POS_TAB[15] = {
    143, 141, 7, 10, 132, 13, 128, 18, 124, 22, 120, 26, 116, 30, 112
};

static void next_random16(RiverGenState *s)
{
    uint8_t tap   = (uint8_t)(((s->random_hi >> 7) ^ (s->random_hi >> 4)) & 1);
    uint8_t carry = (uint8_t)((s->random_lo >> 7) & 1);
    s->random_lo  = (uint8_t)((s->random_lo << 1) | tap);
    s->random_hi  = (uint8_t)((s->random_hi << 1) | carry);
}

static void save_section(RiverGenState *s)
{
    uint8_t lvl = s->level;
    if (lvl >= 48) {
        lvl = 46;
    }
    s->random_lo_save2 = s->random_lo_save;
    s->random_hi_save2 = s->random_hi_save;
    s->random_lo_save  = s->random_lo;
    s->random_hi_save  = s->random_hi;
    s->level = (uint8_t)(lvl + 1);
}

void river_gen_init_new_game(RiverGenState *s)
{
    s->level           = 1;
    s->random_lo_save  = CFG_SEED_LO;
    s->random_hi_save  = CFG_SEED_HI;
    s->random_lo_save2 = CFG_SEED_LO;
    s->random_hi_save2 = CFG_SEED_HI;
    river_gen_restart_section(s);
}

void river_gen_restart_section(RiverGenState *s)
{
    s->random_lo       = s->random_lo_save;
    s->random_hi       = s->random_hi_save;
    s->section_block   = 17;
    s->block_part      = 1;
    s->pf1_pat_id      = 12;
    s->pf_state        = 0;
    s->is_bright_green = (uint8_t)(s->level & 1);
    s->section_end     = 0;
}

void river_gen_on_player_crash(RiverGenState *s, uint8_t bottom_bright, uint8_t top_bright, uint8_t top_is_road)
{
    uint8_t lvl;

    if (bottom_bright == top_bright) {
        return;
    }
    if (s->section_end != 0) {
        if (top_is_road) {
            save_section(s);
        }
        return;
    }
    if (!top_is_road) {
        lvl = (uint8_t)(s->level - 1);
        if (lvl == 46) {
            lvl = 48; /* exact 6502 LooseJet quirk, do not "fix" */
        }
        s->level = lvl;
        s->random_lo_save = s->random_lo_save2;
        s->random_hi_save = s->random_hi_save2;
    }
}

static uint8_t pick_random_pf_id(const RiverGenState *s, uint8_t valley_width)
{
    uint8_t max_id = (valley_width != 0) ? 8 : ((s->pf_state & 0x80) ? 13 : 14);
    uint8_t a = (uint8_t)(s->random_lo & 0x0F);
    if (a < 2) {
        a = (uint8_t)(a + 2);
    }
    if (a > max_id) {
        a = max_id;
    }
    return a;
}

/* Advances block_part / section_block and the 4-state island machine. */
static void step_playfield(RiverGenState *s, uint8_t valley_width, uint8_t *is_road)
{
    uint8_t bit7;

    s->block_part--;
    if (s->block_part != 0) {
        if ((uint8_t)(s->section_block - 1) == 0) {
            s->section_end     = 0;
            *is_road           = 1;
            s->is_bright_green = (uint8_t)((s->level & 1) ? 0 : 1);
        }
        next_random16(s);
        return;
    }

    s->section_block--;
    if (s->section_block == 0) {
        save_section(s);
        s->section_block = 16;
    }
    next_random16(s);

    if ((uint8_t)(s->section_block - 1) == 0) {
        s->pf_state   = 0;
        s->pf1_pat_id = 12;
    } else if (s->level & 1) {
        s->pf1_pat_id = 7;
    } else if ((uint8_t)(s->section_block - 2) == 0) {
        if (s->pf_state == 0xC0) {
            s->pf_state   = 0x80;
            s->pf1_pat_id = 0;
        } else {
            s->pf_state   = 0x00;
            s->pf1_pat_id = pick_random_pf_id(s, valley_width);
        }
    } else {
        bit7 = (uint8_t)(((s->pf_state << 1) ^ s->pf_state) & 0x80);
        if (bit7) {
            s->pf_state   = (s->pf_state & 0x40) ? 0xC0 : 0x00;
            s->pf1_pat_id = pick_random_pf_id(s, valley_width);
        } else if ((s->random_lo & 0x30) == 0) {
            s->pf_state   = (s->pf_state & 0x80) ? 0x80 : (uint8_t)(s->pf_state | 0x40);
            s->pf1_pat_id = 0;
        } else {
            s->pf1_pat_id = pick_random_pf_id(s, valley_width);
        }
    }
    s->block_part = 2;
}

void river_gen_next_block(RiverGenState *s, RiverBlock *out)
{
    uint8_t valley_width;
    uint8_t prev_id;
    uint8_t is_road;
    uint8_t obj_type;
    uint8_t obj_x;
    uint8_t obj_dir;
    uint8_t obj_size;
    uint8_t force_house;
    uint8_t thresh;
    uint8_t mask;
    uint8_t min_id;
    uint8_t max_id;
    uint8_t max_x;
    uint8_t ship_limit;
    uint8_t offset;
    uint8_t not_fuel;
    uint8_t wide;

    valley_width = (s->level < 5) ? 6 : 0;
    prev_id = s->pf1_pat_id;
    is_road = 0;

    step_playfield(s, valley_width, &is_road);

    out->prev_pat_id     = prev_id;
    out->cur_pat_id      = s->pf1_pat_id;
    out->is_island       = (uint8_t)((s->pf_state & 0x80) ? 1 : 0);
    out->is_road         = is_road;
    out->is_bright_green = s->is_bright_green;

    if (is_road) {
        out->obj_type = OBJ_BRIDGE;
        out->obj_x    = 63;
        out->obj_dir  = 0;
        out->obj_size = 4;
        return;
    }

    obj_type = OBJ_FUEL;
    obj_x    = 0;
    obj_dir  = 0;
    obj_size = 1;
    force_house = (uint8_t)((s->section_block + s->block_part) >= 18);

    if (!force_house) {
        /* (64 - level - 1) << 1 : 6502 SBC with C=0 */
        thresh = (uint8_t)((63 - s->level) << 1);
        if (s->random_hi > thresh) {
            mask = (s->level >= 3) ? 0x07 : 0x01;
            obj_type = ENEMY_ID_TAB[s->random_hi & mask];
        } else if ((s->random_lo & 0x40) != 0) {
            force_house = 1;
        }
    }

    if (force_house) {
        obj_type = OBJ_HOUSE;
        obj_size = 2;
        min_id = (s->pf1_pat_id < prev_id) ? s->pf1_pat_id : prev_id;
        if (s->level & 1) {
            obj_x = (uint8_t)((s->random_lo & 0x1F) + 9);
            if (obj_x >= 25) {
                obj_x = (uint8_t)(obj_x + 93);
            }
        } else if ((s->pf_state & 0x80) && (min_id != 0)) {
            obj_x = 71;
        } else {
            obj_x = SHAPE_POS_TAB[min_id];
        }
        obj_dir = (uint8_t)((s->random_lo & 0x80) ? 1 : 0);
    } else {
        if (obj_type == OBJ_SHIP) {
            obj_size = 2;
        }
        max_id = (s->pf1_pat_id >= prev_id) ? s->pf1_pat_id : prev_id;
        if ((s->pf1_pat_id == prev_id) && (s->level & 1)) {
            max_x = (uint8_t)(((obj_size == 1) ? 106 : 97) - valley_width);
            obj_x = (uint8_t)((s->random_lo & 0x3F) + 46 + valley_width);
            if (obj_x > max_x) {
                obj_x = max_x;
            }
            obj_dir = (uint8_t)((obj_type != OBJ_FUEL && (s->random_lo & 0x80)) ? 1 : 0);
        } else {
            ship_limit = (s->pf_state & 0x80) ? 10 : 13;
            if (max_id > ship_limit && obj_type == OBJ_SHIP) {
                obj_type = OBJ_HELI1;
                obj_size = 1;
            }
            offset   = (uint8_t)(max_id << 2);
            not_fuel = (uint8_t)((obj_type != OBJ_FUEL) ? 1 : 0);
            wide     = (uint8_t)((obj_size == 2) ? 10 : 0);
            if (offset != 0 && (s->pf_state & 0x80)) {
                if (s->random_lo & 0x80) {
                    obj_x = (uint8_t)(80 + offset + 2 + valley_width);
                } else {
                    obj_x = (uint8_t)(80 - offset - 9 - not_fuel - valley_width - wide);
                    if (not_fuel) {
                        obj_dir = 1;
                    }
                }
            } else {
                if ((s->random_lo & 0x80) == 0) {
                    obj_x = (uint8_t)(16 + offset + 2 + valley_width);
                } else {
                    obj_x = (uint8_t)(160 - (16 + offset) - 9 - not_fuel - valley_width - wide);
                    if (not_fuel) {
                        obj_dir = 1;
                    }
                }
            }
        }
    }

    out->obj_type = obj_type;
    out->obj_x    = obj_x;
    out->obj_dir  = obj_dir;
    out->obj_size = obj_size;
}

uint8_t river_row_width(uint8_t prev_id, uint8_t cur_id, uint8_t y)
{
    uint8_t v;

    if (cur_id == prev_id) {
        return cur_id;
    }
    if (cur_id > prev_id) {
        v = (uint8_t)(prev_id + 1 + y);
        return (v < cur_id) ? v : cur_id;
    }
    v = (uint8_t)(cur_id + 16 - y);
    return (v < prev_id) ? v : prev_id;
}

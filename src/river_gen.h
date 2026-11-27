#ifndef RIVER_GEN_H
#define RIVER_GEN_H

#include <stdint.h>

typedef enum {
    OBJ_NONE       = 0,
    OBJ_EXPLOSION1 = 1,
    OBJ_EXPLOSION2 = 2,
    OBJ_EXPLOSION3 = 3,
    OBJ_PLANE      = 4,
    OBJ_HELI0      = 5,
    OBJ_HELI1      = 6,
    OBJ_SHIP       = 7,
    OBJ_BRIDGE     = 8,
    OBJ_HOUSE      = 9,
    OBJ_FUEL       = 10
} RiverObjType;

typedef struct {
    uint8_t prev_pat_id;     /* 0..14 */
    uint8_t cur_pat_id;      /* 0..14 */
    uint8_t is_island;       /* 0 or 1 */
    uint8_t is_road;         /* 0 or 1 */
    uint8_t is_bright_green; /* 0 or 1 */
    uint8_t obj_type;        /* RiverObjType */
    uint8_t obj_x;           /* 0..159 (left-edge pixel X) */
    uint8_t obj_dir;         /* 0 = facing right, 1 = facing left */
    uint8_t obj_size;        /* 1 = 8px, 2 = 16px, 4 = 32px */
} RiverBlock;

typedef struct {
    uint8_t random_lo;
    uint8_t random_hi;
    uint8_t random_lo_save;
    uint8_t random_hi_save;
    uint8_t random_lo_save2;
    uint8_t random_hi_save2;
    uint8_t level;           /* 1..48 */
    uint8_t section_block;   /* 17 initially, then 16..1 */
    uint8_t block_part;      /* 1 initially, then 2..1 */
    uint8_t pf1_pat_id;      /* 0..14 */
    uint8_t pf_state;        /* bit 7: ISLAND_FLAG (0x80), bit 6: CHANGE_FLAG (0x40) */
    uint8_t is_bright_green; /* carried color flag across blocks */
    uint8_t section_end;     /* 0 at bridge, >0 once bridge hit/destroyed */
} RiverGenState;

void river_gen_init_new_game(RiverGenState *s);
void river_gen_restart_section(RiverGenState *s);
void river_gen_on_player_crash(RiverGenState *s, uint8_t bottom_bright, uint8_t top_bright, uint8_t top_is_road);
void river_gen_next_block(RiverGenState *s, RiverBlock *out);
uint8_t river_row_width(uint8_t prev_id, uint8_t cur_id, uint8_t y);

#endif
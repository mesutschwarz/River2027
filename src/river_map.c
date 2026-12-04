/* src/river_map.c */
#include "river_map.h"
#include "assets/bg_tiles.h"

static const uint8_t PAT_TO_TILE[256] = {
    0x00, 0x01, 0x02, 0x00, 0x00, 0x03, 0x00, 0x04, 0x00, 0x00, 0x05, 0x06, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x00, 0x0A,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x0C, 0x00, 0x00, 0x00, 0x0D, 0x0E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0F,
    0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x13, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x15, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x16, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x17, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x19, 0x1A, 0x1B};

#define TILE_FULL 0x1B  /* PAT_TO_TILE[0xFF] */
#define TILE_EMPTY 0x00 /* PAT_TO_TILE[0x00] */

/* Performance (CI profile showed ~60 scanlines per call on SM83): bank and
 * island edges move by at most one playfield column per double-line, so in a
 * tile row only the 1-3 columns between the narrowest and the widest edge
 * need the per-pixel pattern code. All other columns are solid bank or open
 * water and are filled directly. The output is bit-identical to the original
 * full computation (test/reference/river_map_ref.c, host test [3]). */
void river_build_tile_row(const RiverBlock *b, uint8_t tr, uint8_t out_tiles[20])
{
    uint8_t tc;
    uint8_t k;
    uint8_t w[4];
    uint8_t base_y;
    uint8_t lo;
    uint8_t hi;
    uint8_t cL;
    uint8_t codeL;
    uint8_t codeR;
    uint8_t edge;
    uint8_t isl_start;
    uint8_t b0;
    uint8_t b1;

    if (b->is_road)
    {
        uint8_t road_tile = (uint8_t)(BG_TILE_ROAD_BASE + tr);
        uint8_t bridge_tile = (uint8_t)(BG_TILE_BRIDGE_BASE + tr);
        for (tc = 0; tc < 8; tc++)
            out_tiles[tc] = road_tile;
        /* bridge: own end tiles for the posts at both sides */
        out_tiles[8] = (uint8_t)(BG_TILE_BRIDGE_L_BASE + tr);
        out_tiles[9] = bridge_tile;
        out_tiles[10] = bridge_tile;
        out_tiles[11] = (uint8_t)(BG_TILE_BRIDGE_R_BASE + tr);
        for (tc = 12; tc < 20; tc++)
            out_tiles[tc] = road_tile;
        return;
    }

    base_y = (uint8_t)(tr << 2);
    w[0] = river_row_width(b->prev_pat_id, b->cur_pat_id, (uint8_t)(base_y + 3));
    w[1] = river_row_width(b->prev_pat_id, b->cur_pat_id, (uint8_t)(base_y + 2));
    w[2] = river_row_width(b->prev_pat_id, b->cur_pat_id, (uint8_t)(base_y + 1));
    w[3] = river_row_width(b->prev_pat_id, b->cur_pat_id, base_y);

    lo = w[0];
    hi = w[0];
    for (k = 1; k < 4; k++)
    {
        if (w[k] < lo)
            lo = w[k];
        if (w[k] > hi)
            hi = w[k];
    }

    if (!b->is_island)
    {
        /* bank edge (in 4px PF columns) is 4 + w for every double-line */
        lo = (uint8_t)(lo + 4);
        hi = (uint8_t)(hi + 4);
        for (tc = 0; tc < 10; tc++)
        {
            cL = (uint8_t)(tc << 1);
            if ((uint8_t)(cL + 2) <= lo)
            {
                out_tiles[tc] = TILE_FULL; /* every row: both PF columns are bank */
                out_tiles[19 - tc] = TILE_FULL;
                continue;
            }
            if (cL >= hi)
            {
                out_tiles[tc] = TILE_EMPTY; /* every row: open water */
                out_tiles[19 - tc] = TILE_EMPTY;
                continue;
            }
            codeL = 0;
            codeR = 0;
            for (k = 0; k < 4; k++)
            {
                edge = (uint8_t)(4 + w[k]);
                codeL = (uint8_t)(codeL << 2);
                codeR = (uint8_t)(codeR << 2);
                if (edge > cL)
                {
                    if (edge == (uint8_t)(cL + 1))
                    {
                        codeL |= 2;
                        codeR |= 1;
                    }
                    else
                    {
                        codeL |= 3;
                        codeR |= 3;
                    }
                }
            }
            out_tiles[tc] = PAT_TO_TILE[codeL];
            out_tiles[19 - tc] = PAT_TO_TILE[codeR];
        }
    }
    else
    {
        /* outer banks: PF columns 0..3 (tiles 0..1); island starts at column 20 - w */
        lo = (uint8_t)(20 - lo); /* latest island start  */
        hi = (uint8_t)(20 - hi); /* earliest island start */
        for (tc = 0; tc < 10; tc++)
        {
            cL = (uint8_t)(tc << 1);
            if (tc < 2 || cL >= lo)
            {
                out_tiles[tc] = TILE_FULL;
                out_tiles[19 - tc] = TILE_FULL;
                continue;
            }
            if ((uint8_t)(cL + 1) < hi)
            {
                out_tiles[tc] = TILE_EMPTY;
                out_tiles[19 - tc] = TILE_EMPTY;
                continue;
            }
            codeL = 0;
            codeR = 0;
            for (k = 0; k < 4; k++)
            {
                isl_start = (uint8_t)(20 - w[k]);
                b0 = (uint8_t)((cL >= isl_start) ? 1 : 0);
                b1 = (uint8_t)(((uint8_t)(cL + 1) >= isl_start) ? 1 : 0);
                codeL = (uint8_t)((codeL << 2) | (b0 << 1) | b1);
                codeR = (uint8_t)((codeR << 2) | (b1 << 1) | b0);
            }
            out_tiles[tc] = PAT_TO_TILE[codeL];
            out_tiles[19 - tc] = PAT_TO_TILE[codeR];
        }
    }
}

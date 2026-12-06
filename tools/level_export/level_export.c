/* tools/level_export/level_export.c - renders one River Raid GB level to a PPM
 *
 * Host-only developer tool (never part of the ROM). It is built and driven by
 * tools/export_levels.py (`make levels`), which turns the PPM into a PNG.
 *
 * The level is NOT re-implemented here: the generator, the tile mapper and the
 * generated graphics of the game are compiled in with #include, so the map is
 * exactly what the ROM produces:
 *   src/river_gen.c               level generator (seed, sections, objects)
 *   src/river_map.c               block -> 20 background tiles per tile row
 *   src/assets/<theme>/bg_tiles.c, sprite_tiles.c, theme.h   graphics, palettes
 * Only the drawing (main.c: write_bkg_row / block_palette / render_sprites) is
 * mirrored below, because main.c needs GBDK hardware headers.
 *
 * What one image shows (bottom = start, the jet flies up):
 *   - the starting road / bridge block of the level (as drawn on respawn or
 *     after the debug-menu level warp: river_gen_restart_section()),
 *   - every block the generator produces until the bridge that ends the level
 *     (that bridge is the top block),
 *   - every object at its spawn position (ships, helicopters and planes move
 *     during play; houses and fuel depots do not).
 *
 * Build (normally done by tools/export_levels.py):
 *   cc -std=c89 -pedantic -Wall -Wextra -O2 -Isrc -Isrc/assets \
 *      -Isrc/assets/original tools/level_export/level_export.c -o level_export
 * usage: level_export LEVEL OUT.ppm [SCALE] [dmg]
 *   LEVEL 1..48, SCALE 1..8 (default 1), "dmg" = DMG grey shades instead of
 *   the CGB palettes. Prints one line of statistics to stdout.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

/* GBDK types / macros used by the generated theme.h */
typedef uint32_t palette_color_t;
#define RGB8(r, g, b) ((palette_color_t)(((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b)))

/* --- game code (compiled in unchanged) --------------------------------- */
#include "river_gen.c"
#include "river_map.c"
#include "bg_tiles.c"
#include "sprite_tiles.c"
#include "palettes.h"
#include "theme.h"

/* same values as src/game_logic.h (that header pulls in GBDK) */
#define BLOCK_HEIGHT 32
#define SCREEN_W 160
#define MAX_BLOCKS 64
#define S_FLIPX 0x20U

/* DMG: BGP = OBP0 = OBP1 = 0xE4 (main.c), colour index 0..3 = white..black */
static const palette_color_t DMG_SHADES[4] = {
    RGB8(224, 248, 208), RGB8(136, 192, 112), RGB8(52, 104, 86), RGB8(8, 24, 32)};

static RiverBlock blocks[MAX_BLOCKS];
static uint8_t nblocks;
static uint8_t *img;
static unsigned img_h;
static int dmg;

static void put_px(int x, int y, palette_color_t c)
{
    uint8_t *p;
    if (x < 0 || x >= SCREEN_W || y < 0 || (unsigned)y >= img_h)
    {
        return;
    }
    p = img + ((unsigned)y * SCREEN_W + (unsigned)x) * 3U;
    p[0] = (uint8_t)(c >> 16);
    p[1] = (uint8_t)(c >> 8);
    p[2] = (uint8_t)c;
}

/* 2bpp tile pixel: colour index 0..3 */
static uint8_t tile_px(const uint8_t *tile, uint8_t x, uint8_t y)
{
    uint8_t lo = tile[y * 2U];
    uint8_t hi = tile[y * 2U + 1U];
    uint8_t b = (uint8_t)(7U - x);
    return (uint8_t)((((hi >> b) & 1U) << 1) | ((lo >> b) & 1U));
}

static void draw_bg_tile(uint8_t tile, uint8_t pal, int x0, int y0)
{
    uint8_t x, y, ci;
    const uint8_t *t = &bg_tile_data[tile * 16U];
    for (y = 0; y < 8; y++)
    {
        for (x = 0; x < 8; x++)
        {
            ci = tile_px(t, x, y);
            put_px(x0 + x, y0 + y, dmg ? DMG_SHADES[ci] : bg_palettes[pal * 4U + ci]);
        }
    }
}

/* main.c PUT_SPR: (x, y) is the top-left pixel, colour 0 is transparent */
static void draw_spr(uint8_t tile, int x0, int y0, uint8_t prop)
{
    uint8_t x, y, ci;
    const uint8_t *t = &sprite_tile_data[tile * 16U];
    uint8_t pal = (uint8_t)(prop & 7U);
    for (y = 0; y < 8; y++)
    {
        for (x = 0; x < 8; x++)
        {
            ci = tile_px(t, (prop & S_FLIPX) ? (uint8_t)(7U - x) : x, y);
            if (ci != 0)
            {
                put_px(x0 + x, y0 + y, dmg ? DMG_SHADES[ci] : spr_palettes[pal * 4U + ci]);
            }
        }
    }
}

/* main.c block_palette() + write_bkg_row() bridge columns */
static uint8_t tile_palette(const RiverBlock *b, uint8_t tr, uint8_t col)
{
    if (b->is_road && tr < 3)
    {
        return (col >= BRIDGE_COL_FIRST && col <= BRIDGE_COL_LAST) ? PAL_BRIDGE : PAL_ROAD;
    }
    return b->is_bright_green ? PAL_BRIGHT : PAL_DARK;
}

/* main.c render_sprites(), one object; sy_bot = bottom pixel row of the object */
static void draw_object(const RiverBlock *b, int sy_bot)
{
    int x = b->obj_x;
    int y8 = sy_bot - 8;
    uint8_t prop = b->obj_dir ? S_FLIPX : 0U;

    switch (b->obj_type)
    {
    case OBJ_PLANE:
        draw_spr(SPR_PLANE, x, y8, (uint8_t)(prop | SPAL_PLANE));
        break;
    case OBJ_HELI0:
    case OBJ_HELI1:
        draw_spr((b->obj_type == OBJ_HELI0) ? SPR_HELI0 : SPR_HELI1, x, y8, (uint8_t)(prop | SPAL_HELI));
        break;
    case OBJ_SHIP:
        draw_spr(prop ? SPR_SHIP_R : SPR_SHIP_L, x, y8, (uint8_t)(prop | SPAL_ENEMY));
        draw_spr(prop ? SPR_SHIP_L : SPR_SHIP_R, x + 8, y8, (uint8_t)(prop | SPAL_ENEMY));
        break;
    case OBJ_FUEL:
        draw_spr(SPR_FUEL_T, x, sy_bot - 24, SPAL_FUEL);
        draw_spr(SPR_FUEL_M, x, sy_bot - 16, SPAL_FUEL);
        draw_spr(SPR_FUEL_B, x, y8, SPAL_FUEL);
        break;
    case OBJ_HOUSE:
        if (prop)
        {
            draw_spr(SPR_HOUSE_TR, x, sy_bot - 16, (uint8_t)(S_FLIPX | HOUSE_PAL_TR));
            draw_spr(SPR_HOUSE_TL, x + 8, sy_bot - 16, (uint8_t)(S_FLIPX | HOUSE_PAL_TL));
            draw_spr(SPR_HOUSE_BR, x, y8, (uint8_t)(S_FLIPX | HOUSE_PAL_BR));
            draw_spr(SPR_HOUSE_BL, x + 8, y8, (uint8_t)(S_FLIPX | HOUSE_PAL_BL));
        }
        else
        {
            draw_spr(SPR_HOUSE_TL, x, sy_bot - 16, HOUSE_PAL_TL);
            draw_spr(SPR_HOUSE_TR, x + 8, sy_bot - 16, HOUSE_PAL_TR);
            draw_spr(SPR_HOUSE_BL, x, y8, HOUSE_PAL_BL);
            draw_spr(SPR_HOUSE_BR, x + 8, y8, HOUSE_PAL_BR);
        }
        break;
    default:
        break; /* OBJ_NONE, OBJ_BRIDGE (background tiles) */
    }
}

/* Start road + generated blocks up to and including the closing bridge. */
static int build_level(uint8_t level)
{
    RiverGenState s;
    RiverBlock b;
    unsigned guard;

    /* debug/cheats.c cheats_warp(): replay from the seed to the level */
    river_gen_init_new_game(&s);
    for (guard = 0; s.level != level && guard < 4000U; guard++)
    {
        river_gen_next_block(&s, &b);
    }
    if (s.level != level)
    {
        return 0;
    }
    river_gen_restart_section(&s); /* game_respawn() */

    /* game_logic.c game_respawn(): the starting road (no bridge object) */
    memset(&blocks[0], 0, sizeof(blocks[0]));
    blocks[0].prev_pat_id = 12;
    blocks[0].cur_pat_id = 12;
    blocks[0].is_road = 1;
    blocks[0].is_bright_green = (uint8_t)(level & 1);
    blocks[0].obj_type = OBJ_NONE;
    blocks[0].obj_size = 1;
    nblocks = 1;

    while (nblocks < MAX_BLOCKS)
    {
        river_gen_next_block(&s, &blocks[nblocks]);
        nblocks++;
        if (blocks[nblocks - 1].is_road)
        {
            return 1;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    int level;
    int scale = 1;
    unsigned i, tr, tc, sy, sx;
    int y_top;
    uint8_t row[20];
    unsigned counts[11];
    unsigned islands = 0;
    FILE *f;
    const uint8_t *src;

    if (argc < 3)
    {
        fprintf(stderr, "usage: %s LEVEL OUT.ppm [SCALE] [dmg]\n", argv[0]);
        return 2;
    }
    level = atoi(argv[1]);
    if (argc > 3)
    {
        scale = atoi(argv[3]);
    }
    dmg = (argc > 4 && strcmp(argv[4], "dmg") == 0);
    if (level < 1 || level > 48 || scale < 1 || scale > 8)
    {
        fprintf(stderr, "level must be 1..48 and scale 1..8\n");
        return 2;
    }
    if (!build_level((uint8_t)level))
    {
        fprintf(stderr, "level %d: no closing bridge within %d blocks\n", level, MAX_BLOCKS);
        return 1;
    }

    img_h = (unsigned)nblocks * BLOCK_HEIGHT;
    img = (uint8_t *)calloc((size_t)img_h * SCREEN_W * 3U, 1);
    if (img == NULL)
    {
        return 1;
    }
    memset(counts, 0, sizeof(counts));

    /* background: block i has its bottom at image row img_h-1-i*32,
     * tile row tr (0 = bottom) at the top y below */
    for (i = 0; i < nblocks; i++)
    {
        for (tr = 0; tr < 4; tr++)
        {
            y_top = (int)img_h - (int)(i * BLOCK_HEIGHT) - (int)((tr + 1U) * 8U);
            river_build_tile_row(&blocks[i], (uint8_t)tr, row);
            for (tc = 0; tc < 20; tc++)
            {
                draw_bg_tile(row[tc], tile_palette(&blocks[i], (uint8_t)tr, (uint8_t)tc), (int)(tc * 8U), y_top);
            }
        }
    }
    /* objects: main.c rel = world_y_bot + 4 - world_y -> 4px above block bottom */
    for (i = 0; i < nblocks; i++)
    {
        draw_object(&blocks[i], (int)img_h - 1 - (int)(i * BLOCK_HEIGHT) - 4);
        islands += blocks[i].is_island;
        if (blocks[i].obj_type < 11)
        {
            counts[blocks[i].obj_type]++;
        }
    }

    f = fopen(argv[2], "wb");
    if (f == NULL)
    {
        fprintf(stderr, "cannot write %s\n", argv[2]);
        return 1;
    }
    fprintf(f, "P6\n%u %u\n255\n", (unsigned)(SCREEN_W * scale), img_h * (unsigned)scale);
    for (sy = 0; sy < img_h * (unsigned)scale; sy++)
    {
        src = img + (sy / (unsigned)scale) * SCREEN_W * 3U;
        for (sx = 0; sx < (unsigned)(SCREEN_W * scale); sx++)
        {
            fwrite(src + (sx / (unsigned)scale) * 3U, 1, 3, f);
        }
    }
    fclose(f);
    free(img);

    /* one line for tools/export_levels.py */
    printf("level=%d blocks=%u height=%u island_blocks=%u ships=%u helicopters=%u planes=%u fuel=%u houses=%u\n",
           level, (unsigned)nblocks, img_h, islands,
           counts[OBJ_SHIP], counts[OBJ_HELI0] + counts[OBJ_HELI1], counts[OBJ_PLANE],
           counts[OBJ_FUEL], counts[OBJ_HOUSE]);
    return 0;
}

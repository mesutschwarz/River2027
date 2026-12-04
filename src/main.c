/* src/main.c - GBDK-2020 hardware loop, VRAM streaming, HUD, OAM, CGB palettes
 *
 * Frame contract (see Technical.md):
 *   Phase A (active display): input, game_step_frame(), build next BG row,
 *            prepare HUD buffers, write shadow_OAM.
 *   Phase B: vsync()  (GBDK VBL ISR copies shadow_OAM via OAM DMA)
 *   Phase C (VBlank): SCY/palette, at most ONE VRAM job group per frame
 *            (BG row [+CGB attrs] and/or bridge clear, otherwise HUD), sound.
 */
#include <gb/gb.h>
#include <gb/cgb.h>
#include <stdint.h>
#include "river_gen.h"
#include "river_map.h"
#include "game_logic.h"
#include "sound.h"
#include "assets/bg_tiles.h"
#include "assets/hud_tiles.h"
#include "assets/sprite_tiles.h"
#include "version.h"

/* Version tag stored in ROM (find it with a hex viewer / `strings`) */
const char game_version_tag[] = "RIVER RAID GB v" GAME_VERSION_STRING;

/* ---- Performance counters (read by tools/profile_rom.py via the .noi map) ---- */
uint16_t perf_frames;     /* main-loop iterations */
uint16_t perf_lag_frames; /* VBlanks missed because a frame overran */
uint8_t perf_ly_max;      /* latest scanline at which Phase A finished (0..143) */
uint8_t perf_late_frames; /* frames where Phase A ended inside VBlank (saturating) */
/* Per-iteration cost: scanlines from vsync() return (Phase C) to the next vsync()
 * call (end of Phase A). Budget is 154 lines; more means a dropped frame. */
uint16_t perf_cost;
uint8_t perf_ctx;  /* PERF_CTX_* bits for that iteration */
uint8_t perf_mode; /* game_mode at the end of Phase A */
uint8_t perf_spr;  /* hardware sprites used */

#define PERF_CTX_NEWBLK 0x01   /* river_gen_next_block() ran this frame */
#define PERF_CTX_ROWBUILD 0x02 /* river_build_tile_row() ran in Phase A */
#define PERF_CTX_HUDPREP 0x04  /* HUD buffers were prepared */
#define PERF_CTX_REDRAW 0x08   /* full LCD-off redraw in Phase C */
#define PERF_CTX_ROWWRITE 0x10 /* BG row written in Phase C */
#define PERF_CTX_HUDFLUSH 0x20 /* HUD written in Phase C */
#define PERF_CTX_BRIDGE 0x40   /* bridge cleared in Phase C */

/* Frame-relative line: 0 at VBlank start (when sys_time increments) .. 153 */
static uint8_t frame_line(uint8_t ly)
{
    return (uint8_t)((ly >= 144) ? (ly - 144) : (ly + 10));
}

static GameState game;
static uint8_t row_buf[20];
static uint8_t hud_score_buf[6];
static uint8_t hud_gauge_top_row[5];
static uint8_t hud_gauge_bot_row[5];
static uint8_t hud_player_buf[2];
static uint8_t needle_tile_top[16];
static uint8_t needle_tile_bot[16];
static uint8_t prev_spr_count = 0;
static uint8_t is_cgb = 0;
static uint8_t last_flash = 0;

/* 1-row-per-frame streaming queue */
static RiverBlock stream_blk;
static uint16_t stream_wy;
static uint8_t stream_tr = 4;
static uint8_t prebuilt_row[20];
static uint8_t prebuilt_pal = 0;
/* HUD parts prepared in RAM (Phase A) but not yet written to VRAM (Phase C) */
static uint8_t hud_pending = 0;
static uint8_t prebuilt_bg_row = 0;
static uint8_t prebuilt_ready = 0;

/* ---- CGB palettes (ignored on DMG) ----
 * Artwork and colour-index legend: the text files in art/ (tools/gen_assets.py).
 * BG palette 0/1 alternate per section like Atari bright/dark green banks:
 *   0 water, 1 grass tuft, 2 bank/island, 3 dark edge.
 * Road palette (rows tr 0..2 of the road block): 0 water (shot bridge),
 *   1 asphalt, 2 yellow line/railing, 3 dark edge.
 * HUD: gauge rows use PAL_HUD (3 = black frame, 0 = yellow needle),
 *   score/lives/logo rows use PAL_HUD_TEXT (3 = yellow text). */
#define PAL_BRIGHT 0
#define PAL_DARK 1
#define PAL_ROAD 2
#define PAL_HUD 3
#define PAL_HUD_TEXT 4
#define BG_PAL_COUNT 5
#define BG_FLASH_PAL_COUNT 3 /* sections + road flash when a bridge is hit */

static const palette_color_t bg_palettes[BG_PAL_COUNT * 4] = {
    RGB8(64, 96, 232), RGB8(144, 224, 96), RGB8(96, 192, 64), RGB8(24, 72, 24),     /* 0: bright green section */
    RGB8(64, 96, 232), RGB8(80, 160, 56), RGB8(40, 128, 40), RGB8(16, 48, 16),      /* 1: dark green section */
    RGB8(64, 96, 232), RGB8(120, 120, 128), RGB8(240, 200, 48), RGB8(40, 40, 40),   /* 2: road / bridge */
    RGB8(240, 224, 72), RGB8(144, 144, 144), RGB8(72, 72, 72), RGB8(0, 0, 0),       /* 3: HUD gauge */
    RGB8(240, 224, 72), RGB8(144, 144, 144), RGB8(72, 72, 72), RGB8(240, 224, 72)   /* 4: HUD text */
};
static const palette_color_t bg_palettes_flash[BG_FLASH_PAL_COUNT * 4] = {
    RGB8(232, 232, 232), RGB8(240, 160, 128), RGB8(232, 96, 64), RGB8(64, 16, 16),
    RGB8(232, 232, 232), RGB8(224, 136, 104), RGB8(200, 72, 48), RGB8(64, 16, 16),
    RGB8(232, 232, 232), RGB8(200, 200, 200), RGB8(240, 120, 64), RGB8(64, 16, 16)
};
/* Sprite palettes (colour 0 is transparent) */
static const palette_color_t spr_palettes[32] = {
    RGB8(0, 0, 0), RGB8(255, 248, 200), RGB8(240, 200, 48), RGB8(112, 72, 0),    /* 0: jet, missile */
    RGB8(0, 0, 0), RGB8(224, 224, 224), RGB8(200, 48, 40), RGB8(40, 40, 48),     /* 1: tanker ship */
    RGB8(0, 0, 0), RGB8(248, 248, 248), RGB8(216, 40, 40), RGB8(112, 16, 16),    /* 2: fuel depot */
    RGB8(0, 0, 0), RGB8(248, 232, 184), RGB8(208, 56, 40), RGB8(64, 32, 16),     /* 3: house */
    RGB8(0, 0, 0), RGB8(248, 240, 120), RGB8(240, 136, 32), RGB8(184, 32, 16),   /* 4: explosion */
    RGB8(0, 0, 0), RGB8(176, 224, 248), RGB8(80, 120, 40), RGB8(16, 24, 16),     /* 5: helicopter */
    RGB8(0, 0, 0), RGB8(248, 248, 248), RGB8(168, 176, 200), RGB8(32, 40, 72),   /* 6: enemy jet */
    RGB8(0, 0, 0), RGB8(152, 224, 96), RGB8(24, 104, 24), RGB8(80, 48, 16)       /* 7: tree */
};
#define SPAL_JET 0
#define SPAL_ENEMY 1
#define SPAL_FUEL 2
#define SPAL_HOUSE 3
#define SPAL_EXPLOSION 4
#define SPAL_HELI 5
#define SPAL_PLANE 6
#define SPAL_TREE 7

static uint8_t wy_to_bg_row(uint16_t block_wy, uint8_t tr)
{
    return (uint8_t)((13 - (uint8_t)((block_wy >> 3) + tr)) & 31);
}

/* CGB: palette currently stored in the attribute map for each of the 32 BG
 * rows. The attribute row is only rewritten when the palette changes (once
 * per section), which keeps the usual VBlank write at 20 bytes on CGB too. */
static uint8_t bg_row_pal[32];
static uint8_t attr_buf[20];
static uint8_t attr_buf_pal = 0xFF;

static void write_bkg_row(uint8_t bg_row, const uint8_t *tiles, uint8_t pal)
{
    uint8_t i;

    if (is_cgb && bg_row_pal[bg_row] != pal)
    {
        if (attr_buf_pal != pal)
        {
            for (i = 0; i < 20; i++)
            {
                attr_buf[i] = pal;
            }
            attr_buf_pal = pal;
        }
        VBK_REG = 1; /* attribute map */
        set_bkg_tiles(0, bg_row, 20, 1, attr_buf);
        VBK_REG = 0;
        bg_row_pal[bg_row] = pal;
    }
    set_bkg_tiles(0, bg_row, 20, 1, tiles);
}

/* CGB palette for tile row tr of a block: road rows 0..2 use the road palette,
 * everything else (including the grass strip above the road) the section one. */
static uint8_t block_palette(const RiverBlock *b, uint8_t tr)
{
    if (b->is_road && tr < 3)
    {
        return PAL_ROAD;
    }
    return b->is_bright_green ? PAL_BRIGHT : PAL_DARK;
}

static void draw_all_slots_lcd_off(void)
{
    uint8_t i, tr;
    const ActiveBlock *ab;

    DISPLAY_OFF;
    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        ab = &game.slots[i];
        if (!ab->active)
        {
            continue;
        }
        for (tr = 0; tr < 4; tr++)
        {
            river_build_tile_row(&ab->blk, tr, row_buf);
            write_bkg_row(wy_to_bg_row(ab->world_y_bot, tr), row_buf, block_palette(&ab->blk, tr));
        }
    }
    SCY_REG = (uint8_t)(0U - (uint8_t)game.world_y);
    DISPLAY_ON;
}

static void clear_bridge_in_vram(uint16_t block_wy)
{
    static const uint8_t water4[4] = {BG_TILE_WATER, BG_TILE_WATER, BG_TILE_WATER, BG_TILE_WATER};
    uint8_t tr;
    for (tr = 0; tr < 4; tr++)
    {
        set_bkg_tiles(8, wy_to_bg_row(block_wy, tr), 4, 1, water4);
    }
}

/* Composites a crisp 1px needle (color 0 = white/yellow) over the editable 5x2 fuel gauge tiles */
static void prepare_fuel_gauge_needle(void)
{
    uint8_t px = (uint8_t)(4 + (game.fuel_hi >> 3)); /* 4..35 across E..1/2..F */
    uint8_t col = (uint8_t)(px >> 3);                /* 0..4 */
    uint8_t mask = (uint8_t)(0x80 >> (px & 7));
    uint8_t inv = (uint8_t)(~mask);
    uint16_t off_t = (uint16_t)col * 16U;
    uint16_t off_b = (uint16_t)(5U + col) * 16U;
    uint8_t i, y;

    for (i = 0; i < 16; i++)
    {
        needle_tile_top[i] = hud_tile_data[HUD_GAUGE_DATA_OFFSET + off_t + i];
        needle_tile_bot[i] = hud_tile_data[HUD_GAUGE_DATA_OFFSET + off_b + i];
    }
    for (y = 4; y < 8; y++)
    {
        needle_tile_top[y * 2] &= inv;
        needle_tile_top[y * 2 + 1] &= inv;
    }
    for (y = 0; y < 6; y++)
    {
        needle_tile_bot[y * 2] &= inv;
        needle_tile_bot[y * 2 + 1] &= inv;
    }
    for (i = 0; i < 5; i++)
    {
        hud_gauge_top_row[i] = (i == col) ? TILE_HUD_NEEDLE_TOP : (uint8_t)(TILE_HUD_GAUGE_TOP + i);
        hud_gauge_bot_row[i] = (i == col) ? TILE_HUD_NEEDLE_BOT : (uint8_t)(TILE_HUD_GAUGE_BOT + i);
    }
}

/* Title: "1P"/"2P" = selected player count. 2-player game: "P1"/"P2" = current player. */
static void prepare_player_indicator(void)
{
    if (game.attract || game.game_mode == MODE_GAME_OVER)
    {
        hud_player_buf[0] = (uint8_t)(TILE_HUD_DIGIT_0 + game.num_players);
        hud_player_buf[1] = TILE_HUD_LETTER_P;
    }
    else if (game.num_players == 2)
    {
        hud_player_buf[0] = TILE_HUD_LETTER_P;
        hud_player_buf[1] = (uint8_t)(TILE_HUD_DIGIT_0 + 1 + game.cur_player);
    }
    else
    {
        hud_player_buf[0] = TILE_HUD_BLANK;
        hud_player_buf[1] = TILE_HUD_BLANK;
    }
}

static void prepare_hud_buffers(void)
{
    uint8_t leading;
    uint8_t d;
    uint8_t v;
    uint8_t dirty = game.hud_dirty;

    game.hud_dirty = 0;
    hud_pending |= dirty;

    if (dirty & HUD_DIRTY_SCORE)
    {
        leading = 1;
        for (d = 0; d < 6; d++)
        {
            v = game.score_digits[d];
            if (v == SCORE_DIGIT_BANG)
            {
                leading = 0;
                hud_score_buf[d] = TILE_HUD_BANG;
            }
            else if (leading && v == 0 && d < 5)
            {
                hud_score_buf[d] = TILE_HUD_BLANK;
            }
            else
            {
                leading = 0;
                hud_score_buf[d] = (uint8_t)(TILE_HUD_DIGIT_0 + v);
            }
        }
    }
    if (dirty & HUD_DIRTY_FUEL)
    {
        prepare_fuel_gauge_needle();
    }
    if (dirty & HUD_DIRTY_PLAYER)
    {
        prepare_player_indicator();
    }
}

static void flush_hud_vblank(void)
{
    uint8_t dirty = hud_pending;
    uint8_t ld;

    if (!dirty)
    {
        return;
    }
    if (dirty & HUD_DIRTY_SCORE)
    {
        set_win_tiles(7, 0, 6, 1, hud_score_buf);
    }
    if (dirty & HUD_DIRTY_FUEL)
    {
        set_bkg_data(TILE_HUD_NEEDLE_TOP, 1, needle_tile_top);
        set_bkg_data(TILE_HUD_NEEDLE_BOT, 1, needle_tile_bot);
        set_win_tiles(7, 1, 5, 1, hud_gauge_top_row);
        set_win_tiles(7, 2, 5, 1, hud_gauge_bot_row);
    }
    if (dirty & HUD_DIRTY_LIVES)
    {
        ld = (game.lives == 0) ? TILE_HUD_BLANK : (uint8_t)(TILE_HUD_DIGIT_0 + game.lives);
        set_win_tiles(6, 3, 1, 1, &ld);
    }
    if (dirty & HUD_DIRTY_PLAYER)
    {
        set_win_tiles(14, 3, 2, 1, hud_player_buf);
    }
    hud_pending = 0;
}

static void init_hud_static(void)
{
    uint8_t i;
    uint8_t copy_row[6];

    if (is_cgb)
    {
        /* rows 0 and 3: score, lives, logo, player (yellow text);
         * rows 1..2: fuel gauge (black frame, yellow needle) */
        VBK_REG = 1;
        for (i = 0; i < 20; i++)
        {
            row_buf[i] = PAL_HUD_TEXT;
        }
        set_win_tiles(0, 0, 20, 1, row_buf);
        set_win_tiles(0, 3, 20, 1, row_buf);
        for (i = 0; i < 20; i++)
        {
            row_buf[i] = PAL_HUD;
        }
        set_win_tiles(0, 1, 20, 1, row_buf);
        set_win_tiles(0, 2, 20, 1, row_buf);
        VBK_REG = 0;
    }

    for (i = 0; i < 20; i++)
    {
        row_buf[i] = TILE_HUD_BLANK;
    }
    set_win_tiles(0, 0, 20, 1, row_buf);
    set_win_tiles(0, 1, 20, 1, row_buf);
    set_win_tiles(0, 2, 20, 1, row_buf);
    set_win_tiles(0, 3, 20, 1, row_buf);

    for (i = 0; i < 6; i++)
    {
        copy_row[i] = (uint8_t)(TILE_HUD_COPY_BASE + i);
    }
    set_win_tiles(7, 3, 6, 1, copy_row);
}

/* Performance: sprites are written straight into GBDK's shadow_OAM (copied to
 * OAM by the VBL ISR) through a running pointer instead of calling
 * set_sprite_tile()/set_sprite_prop()/move_sprite() via a 6-argument helper.
 * prop: S_FLIPX for mirrored objects, CGB palette in bits 0..2 (ignored on DMG). */
static volatile OAM_item_t *oam;

#define PUT_SPR(tile_, x_, y_, prop_)               \
    do                                              \
    {                                               \
        oam->y = (uint8_t)((uint8_t)(y_) + 16U);    \
        oam->x = (uint8_t)((uint8_t)(x_) + 8U);     \
        oam->tile = (uint8_t)(tile_);               \
        oam->prop = (uint8_t)(prop_);               \
        oam++;                                      \
        spr++;                                      \
    } while (0)

static void render_sprites(void)
{
    uint8_t spr = 0;
    uint8_t jet_t = SPR_JET_STRAIGHT_T;
    uint8_t jet_b = SPR_JET_STRAIGHT_B;
    uint8_t jet_prop = SPAL_JET;
    uint8_t i, k;
    const ActiveBlock *ab;
    uint16_t rel;
    uint8_t sy_bot;
    uint8_t x, t, y8, prop;
    uint8_t tl, tr, bl, br, et, lp, rp;

    oam = &shadow_OAM[0];

    if (game.game_mode >= 128 && game.game_mode <= MODE_EXPLODING)
    {
        jet_t = SPR_JET_EXPLODE_T;
        jet_b = SPR_JET_EXPLODE_B;
    }
    else if (game.jet_tilted)
    {
        jet_t = SPR_JET_MOVE_T;
        jet_b = SPR_JET_MOVE_B;
        if (game.jet_reflect)
        {
            jet_prop = (uint8_t)(S_FLIPX | SPAL_JET);
        }
    }
    PUT_SPR(jet_t, game.player_x, JET_SCREEN_Y - 16, jet_prop);
    PUT_SPR(jet_b, game.player_x, JET_SCREEN_Y - 8, jet_prop);

    if (game.missile_active)
    {
        PUT_SPR(SPR_MISSILE, game.missile_x, game.missile_y, SPAL_JET);
    }

    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        ab = &game.slots[i];
        t = ab->blk.obj_type;
        if (!ab->active || t == OBJ_NONE || t == OBJ_BRIDGE)
        {
            continue;
        }
        /* rel = distance of the entity base above the viewport bottom.
         * Visible while -8 <= screen y <= VIEWPORT_HEIGHT + 24, i.e.
         * rel <= 119 or rel >= -25 (unsigned wrap), no 16-bit signed math. */
        rel = (uint16_t)(ab->world_y_bot + 4U - game.world_y);
        if (rel > (VIEWPORT_HEIGHT + 7U) && rel < (uint16_t)(0U - 25U))
        {
            continue;
        }
        sy_bot = (uint8_t)((VIEWPORT_HEIGHT - 1) - (uint8_t)rel);

        prop = ab->blk.obj_dir ? S_FLIPX : 0;
        x = ab->blk.obj_x;
        y8 = (uint8_t)(sy_bot - 8);

        if (t == OBJ_PLANE)
        {
            PUT_SPR(SPR_PLANE, x, y8, prop | SPAL_PLANE);
        }
        else if (t == OBJ_HELI0 || t == OBJ_HELI1)
        {
            PUT_SPR((t == OBJ_HELI0) ? SPR_HELI0 : SPR_HELI1, x, y8, prop | SPAL_HELI);
        }
        else if (t == OBJ_SHIP)
        {
            tl = prop ? SPR_SHIP_R : SPR_SHIP_L;
            tr = prop ? SPR_SHIP_L : SPR_SHIP_R;
            PUT_SPR(tl, x, y8, prop | SPAL_ENEMY);
            PUT_SPR(tr, x + 8, y8, prop | SPAL_ENEMY);
        }
        else if (t == OBJ_FUEL)
        {
            PUT_SPR(SPR_FUEL_T, x, sy_bot - 24, SPAL_FUEL);
            PUT_SPR(SPR_FUEL_M, x, sy_bot - 16, SPAL_FUEL);
            PUT_SPR(SPR_FUEL_B, x, y8, SPAL_FUEL);
        }
        else if (t == OBJ_HOUSE)
        {
            /* left art column = house (house palette), right = tree (tree
             * palette); mirrored houses swap the columns and their palettes */
            tl = prop ? SPR_HOUSE_TR : SPR_HOUSE_TL;
            tr = prop ? SPR_HOUSE_TL : SPR_HOUSE_TR;
            bl = prop ? SPR_HOUSE_BR : SPR_HOUSE_BL;
            br = prop ? SPR_HOUSE_BL : SPR_HOUSE_BR;
            lp = prop ? (uint8_t)(S_FLIPX | SPAL_TREE) : SPAL_HOUSE;
            rp = prop ? (uint8_t)(S_FLIPX | SPAL_HOUSE) : SPAL_TREE;
            PUT_SPR(tl, x, sy_bot - 16, lp);
            PUT_SPR(tr, x + 8, sy_bot - 16, rp);
            PUT_SPR(bl, x, y8, lp);
            PUT_SPR(br, x + 8, y8, rp);
        }
        else
        {
            /* OBJ_EXPLOSION1..3 */
            et = (t == OBJ_EXPLOSION2) ? SPR_EXPLOSION2 : SPR_EXPLOSION1;
            if (ab->blk.is_road)
            {
                /* Bridge: Atari TWO_COPIES wide explosion, two copies 16px apart over the bridge */
                PUT_SPR(et, 68, y8, SPAL_EXPLOSION);
                PUT_SPR(et, 84, y8, SPAL_EXPLOSION);
            }
            else
            {
                PUT_SPR(et, x, y8, SPAL_EXPLOSION);
            }
        }
        if (spr >= 36)
        {
            break;
        }
    }

    /* hide sprites used last frame but not this one (y = 0 is off-screen) */
    for (k = spr; k < prev_spr_count; k++)
    {
        oam->y = 0;
        oam++;
    }
    prev_spr_count = spr;
}

static void update_bridge_flash(void)
{
    uint8_t flash = (uint8_t)(game.bridge_flash & 1);

    if (!is_cgb)
    {
        BGP_REG = flash ? 0x1B : 0xE4;
        return;
    }
    if (flash != last_flash)
    {
        set_bkg_palette(0, BG_FLASH_PAL_COUNT, flash ? bg_palettes_flash : bg_palettes);
    }
    last_flash = flash;
}

static void lcd_hud_isr(void)
{
    HIDE_SPRITES;
}

static void vbl_restore_isr(void)
{
    SHOW_SPRITES;
}

void main(void)
{
    uint8_t prev_joy = 0;
    uint8_t joy;
    uint8_t ly;
    uint8_t vram_used;
    uint16_t now;
    uint16_t last_sys;
    uint16_t t0_sys;
    uint8_t t0_line;
    uint8_t ctx;

    is_cgb = (uint8_t)(_cpu == CGB_TYPE);
    for (ly = 0; ly < 32; ly++)
    {
        bg_row_pal[ly] = 0xFF; /* attribute map content unknown */
    }

    DISPLAY_OFF;
    BGP_REG = 0xE4;
    OBP0_REG = 0xE4;
    OBP1_REG = 0xE4;
    if (is_cgb)
    {
        set_bkg_palette(0, BG_PAL_COUNT, bg_palettes);
        set_sprite_palette(0, 8, spr_palettes);
    }

    set_bkg_data(BG_TILE_VRAM_OFFSET, BG_TILE_COUNT, bg_tile_data);
    set_bkg_data(HUD_TILE_VRAM_OFFSET, HUD_TILE_COUNT, hud_tile_data);
    set_sprite_data(0, SPRITE_TILE_COUNT, sprite_tile_data);

    WX_REG = 7;
    WY_REG = VIEWPORT_HEIGHT;
    init_hud_static();

    SPRITES_8x8;
    SHOW_BKG;
    SHOW_WIN;
    SHOW_SPRITES;

    sound_init();

    /* GBDK docs: install ISRs inside a critical section */
    CRITICAL
    {
        STAT_REG = STATF_LYC;
        LYC_REG = VIEWPORT_HEIGHT;
        add_VBL(vbl_restore_isr);
        add_LCD(lcd_hud_isr);
    }
    set_interrupts(VBL_IFLAG | LCD_IFLAG);
    enable_interrupts();

    game_boot(&game);
    prepare_hud_buffers();
    flush_hud_vblank();
    draw_all_slots_lcd_off();
    game.full_redraw_needed = 0;

    perf_frames = 0;
    perf_lag_frames = 0;
    perf_ly_max = 0;
    perf_late_frames = 0;
    perf_cost = 0;
    perf_ctx = 0;
    last_sys = sys_time;
    t0_sys = sys_time;
    t0_line = frame_line(LY_REG);
    ctx = 0;

    while (1)
    {
        /* ---------- Phase A: active display ---------- */
        joy = joypad();
        game_step_frame(&game, joy, prev_joy);
        prev_joy = joy;

        if (game.new_block_pending)
        {
            ctx |= PERF_CTX_NEWBLK;
            stream_blk = game.new_block;
            stream_wy = game.new_block_wy;
            stream_tr = 0;
            game.new_block_pending = 0;
        }
        else if (!prebuilt_ready && stream_tr < 4)
        {
            /* Never build a row in the same frame as river_gen_next_block():
             * spreads the two heaviest jobs over different frames. */
            ctx |= PERF_CTX_ROWBUILD;
            river_build_tile_row(&stream_blk, stream_tr, prebuilt_row);
            prebuilt_pal = block_palette(&stream_blk, stream_tr);
            prebuilt_bg_row = wy_to_bg_row(stream_wy, stream_tr);
            prebuilt_ready = 1;
            stream_tr++;
        }
        else if (game.hud_dirty)
        {
            /* Third heavy job: HUD buffers only on frames without block
             * generation or row building (one heavy job per frame). */
            ctx |= PERF_CTX_HUDPREP;
            prepare_hud_buffers();
        }
        render_sprites();

        perf_frames++;
        ly = LY_REG;
        now = sys_time;
        perf_cost = (uint16_t)((uint16_t)(now - t0_sys) * 154U + frame_line(ly) - t0_line);
        perf_ctx = ctx;
        perf_mode = game.game_mode;
        perf_spr = prev_spr_count;
        if (ly < 144)
        {
            if (ly > perf_ly_max)
            {
                perf_ly_max = ly;
            }
        }
        else if (perf_late_frames != 0xFF)
        {
            perf_late_frames++;
        }

        /* ---------- Phase B ---------- */
        vsync();

        /* ---------- Phase C: VBlank ---------- */
        SCY_REG = (uint8_t)(0U - (uint8_t)game.world_y);
        update_bridge_flash();

        now = sys_time;
        t0_sys = now;
        t0_line = frame_line(LY_REG);
        ctx = 0;
        if ((uint16_t)(now - last_sys) > 1U)
        {
            perf_lag_frames = (uint16_t)(perf_lag_frames + (uint16_t)(now - last_sys) - 1U);
        }
        last_sys = now;

        vram_used = 0;
        if (game.full_redraw_needed)
        {
            ctx |= PERF_CTX_REDRAW;
            draw_all_slots_lcd_off();
            game.full_redraw_needed = 0;
            stream_tr = 4;
            prebuilt_ready = 0;
            last_sys = sys_time; /* LCD off pauses VBlank: not a lag frame */
            t0_sys = sys_time;
            t0_line = frame_line(LY_REG);
            vram_used = 1; /* LCD is back on in active display: HUD next frame */
        }
        else
        {
            if (prebuilt_ready)
            {
                ctx |= PERF_CTX_ROWWRITE;
                write_bkg_row(prebuilt_bg_row, prebuilt_row, prebuilt_pal);
                prebuilt_ready = 0;
                vram_used = 1;
            }
            if (game.bridge_destroyed_flag)
            {
                ctx |= PERF_CTX_BRIDGE;
                clear_bridge_in_vram(game.destroyed_bridge_wy);
                vram_used = 1;
            }
        }
        /* HUD updates are cosmetic: defer them by a frame when the BG stream
         * already used this VBlank, so VRAM writes never spill into the
         * active display (GBDK would busy-wait on STAT and steal CPU time). */
        if (!vram_used && hud_pending)
        {
            ctx |= PERF_CTX_HUDFLUSH;
            flush_hud_vblank();
        }

        sound_update(&game);
    }
}

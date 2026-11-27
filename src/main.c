#include <gb/gb.h>
#include <stdint.h>
#include "river_gen.h"
#include "river_map.h"
#include "game_logic.h"
#include "assets/bg_tiles.h"
#include "assets/hud_tiles.h"
#include "assets/sprite_tiles.h"

static GameState game;
static uint8_t row_buf[20];
static uint8_t hud_score_buf[6];
static uint8_t hud_gauge_top_row[5];
static uint8_t hud_gauge_bot_row[5];
static uint8_t needle_tile_top[16];
static uint8_t needle_tile_bot[16];
static uint8_t prev_spr_count = 0;

/* 1-row-per-frame streaming queue */
static RiverBlock stream_blk;
static uint16_t stream_wy;
static uint8_t stream_tr = 4;
static uint8_t prebuilt_row[20];
static uint8_t prebuilt_bg_row = 0;
static uint8_t prebuilt_ready = 0;

static uint8_t wy_to_bg_row(uint16_t block_wy, uint8_t tr)
{
    return (uint8_t)((13 - (uint8_t)((block_wy >> 3) + tr)) & 31);
}

static void draw_all_slots_lcd_off(void)
{
    uint8_t i, tr;
    DISPLAY_OFF;
    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        const ActiveBlock *ab = &game.slots[i];
        if (!ab->active)
            continue;
        for (tr = 0; tr < 4; tr++)
        {
            river_build_tile_row(&ab->blk, tr, row_buf);
            set_bkg_tiles(0, wy_to_bg_row(ab->world_y_bot, tr), 20, 1, row_buf);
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

static void prepare_hud_buffers(void)
{
    if (game.hud_dirty & 0x01)
    {
        uint8_t leading = 1;
        uint8_t d;
        for (d = 0; d < 6; d++)
        {
            uint8_t v = game.score_digits[d];
            if (leading && v == 0 && d < 5)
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
    if (game.hud_dirty & 0x02)
    {
        prepare_fuel_gauge_needle();
    }
}

static void flush_hud_vblank(void)
{
    uint8_t dirty = game.hud_dirty;
    if (!dirty)
        return;
    if (dirty & 0x01)
    {
        set_win_tiles(7, 0, 6, 1, hud_score_buf);
    }
    if (dirty & 0x02)
    {
        set_bkg_data(TILE_HUD_NEEDLE_TOP, 1, needle_tile_top);
        set_bkg_data(TILE_HUD_NEEDLE_BOT, 1, needle_tile_bot);
        set_win_tiles(7, 1, 5, 1, hud_gauge_top_row);
        set_win_tiles(7, 2, 5, 1, hud_gauge_bot_row);
    }
    if (dirty & 0x04)
    {
        uint8_t ld = (game.lives == 0) ? TILE_HUD_BLANK : (uint8_t)(TILE_HUD_DIGIT_0 + game.lives);
        set_win_tiles(6, 3, 1, 1, &ld);
    }
    game.hud_dirty = 0;
}

static void init_hud_static(void)
{
    uint8_t i;
    uint8_t copy_row[6];

    for (i = 0; i < 20; i++)
        row_buf[i] = TILE_HUD_BLANK;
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

static void set_spr(uint8_t idx, uint8_t tile, uint8_t x, uint8_t y, uint8_t flip)
{
    set_sprite_tile(idx, tile);
    set_sprite_prop(idx, flip ? S_FLIPX : 0);
    move_sprite(idx, (uint8_t)(x + 8), (uint8_t)(y + 16));
}

static void render_sprites(void)
{
    uint8_t spr = 0;
    uint8_t jet_t = SPR_JET_STRAIGHT_T;
    uint8_t jet_b = SPR_JET_STRAIGHT_B;
    uint8_t jet_flip = 0;
    uint8_t i, k;

    if (game.game_mode >= 128 && game.game_mode <= MODE_EXPLODING)
    {
        jet_t = SPR_JET_EXPLODE_T;
        jet_b = SPR_JET_EXPLODE_B;
    }
    else if (game.jet_tilted)
    {
        jet_t = SPR_JET_MOVE_T;
        jet_b = SPR_JET_MOVE_B;
        jet_flip = game.jet_reflect;
    }
    set_spr(spr++, jet_t, game.player_x, (uint8_t)(JET_SCREEN_Y - 16), jet_flip);
    set_spr(spr++, jet_b, game.player_x, (uint8_t)(JET_SCREEN_Y - 8), jet_flip);

    if (game.missile_active)
    {
        set_spr(spr++, SPR_MISSILE, game.missile_x, game.missile_y, 0);
    }

    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        const ActiveBlock *ab = &game.slots[i];
        int16_t sy_bot;
        uint8_t flip, x, t;

        if (!ab->active || ab->blk.obj_type == OBJ_NONE || ab->blk.obj_type == OBJ_BRIDGE)
        {
            continue;
        }
        sy_bot = (int16_t)(VIEWPORT_HEIGHT - 1) - ((int16_t)(ab->world_y_bot + 4) - (int16_t)game.world_y);
        if (sy_bot < -8 || sy_bot > VIEWPORT_HEIGHT + 24)
            continue;

        flip = ab->blk.obj_dir;
        x = ab->blk.obj_x;
        t = ab->blk.obj_type;

        if (t == OBJ_PLANE)
        {
            set_spr(spr++, SPR_PLANE, x, (uint8_t)(sy_bot - 8), flip);
        }
        else if (t == OBJ_HELI0 || t == OBJ_HELI1)
        {
            set_spr(spr++, (t == OBJ_HELI0) ? SPR_HELI0 : SPR_HELI1, x, (uint8_t)(sy_bot - 8), flip);
        }
        else if (t == OBJ_SHIP)
        {
            uint8_t tl = flip ? SPR_SHIP_R : SPR_SHIP_L;
            uint8_t tr = flip ? SPR_SHIP_L : SPR_SHIP_R;
            set_spr(spr++, tl, x, (uint8_t)(sy_bot - 8), flip);
            set_spr(spr++, tr, (uint8_t)(x + 8), (uint8_t)(sy_bot - 8), flip);
        }
        else if (t == OBJ_FUEL)
        {
            set_spr(spr++, SPR_FUEL_T, x, (uint8_t)(sy_bot - 24), 0);
            set_spr(spr++, SPR_FUEL_M, x, (uint8_t)(sy_bot - 16), 0);
            set_spr(spr++, SPR_FUEL_B, x, (uint8_t)(sy_bot - 8), 0);
        }
        else if (t == OBJ_HOUSE)
        {
            uint8_t tl = flip ? SPR_HOUSE_TR : SPR_HOUSE_TL;
            uint8_t tr = flip ? SPR_HOUSE_TL : SPR_HOUSE_TR;
            uint8_t bl = flip ? SPR_HOUSE_BR : SPR_HOUSE_BL;
            uint8_t br = flip ? SPR_HOUSE_BL : SPR_HOUSE_BR;
            set_spr(spr++, tl, x, (uint8_t)(sy_bot - 16), flip);
            set_spr(spr++, tr, (uint8_t)(x + 8), (uint8_t)(sy_bot - 16), flip);
            set_spr(spr++, bl, x, (uint8_t)(sy_bot - 8), flip);
            set_spr(spr++, br, (uint8_t)(x + 8), (uint8_t)(sy_bot - 8), flip);
        }
        else if (t == OBJ_EXPLOSION1 || t == OBJ_EXPLOSION3)
        {
            set_spr(spr++, SPR_EXPLOSION1, x, (uint8_t)(sy_bot - 8), 0);
        }
        else if (t == OBJ_EXPLOSION2)
        {
            set_spr(spr++, SPR_EXPLOSION2, x, (uint8_t)(sy_bot - 8), 0);
        }
        if (spr >= 36)
            break;
    }

    for (k = spr; k < prev_spr_count; k++)
    {
        move_sprite(k, 0, 0);
    }
    prev_spr_count = spr;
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

    DISPLAY_OFF;
    BGP_REG = 0xE4;
    OBP0_REG = 0xE4;
    OBP1_REG = 0xE4;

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

    STAT_REG = STATF_LYC;
    LYC_REG = VIEWPORT_HEIGHT;
    add_VBL(vbl_restore_isr);
    add_LCD(lcd_hud_isr);
    set_interrupts(VBL_IFLAG | LCD_IFLAG);
    enable_interrupts();

    game_init(&game);
    prepare_hud_buffers();
    flush_hud_vblank();
    draw_all_slots_lcd_off();
    game.full_redraw_needed = 0;

    while (1)
    {
        uint8_t joy = joypad();
        game_step_frame(&game, joy, prev_joy);
        prev_joy = joy;

        if (game.new_block_pending)
        {
            stream_blk = game.new_block;
            stream_wy = game.new_block_wy;
            stream_tr = 0;
            game.new_block_pending = 0;
        }
        if (!prebuilt_ready && stream_tr < 4)
        {
            river_build_tile_row(&stream_blk, stream_tr, prebuilt_row);
            prebuilt_bg_row = wy_to_bg_row(stream_wy, stream_tr);
            prebuilt_ready = 1;
            stream_tr++;
        }

        prepare_hud_buffers();
        render_sprites();

        wait_vbl_done();

        SCY_REG = (uint8_t)(0U - (uint8_t)game.world_y);
        BGP_REG = (game.bridge_flash & 1) ? 0x1B : 0xE4;

        if (game.full_redraw_needed)
        {
            draw_all_slots_lcd_off();
            game.full_redraw_needed = 0;
            stream_tr = 4;
            prebuilt_ready = 0;
        }
        else
        {
            if (prebuilt_ready)
            {
                set_bkg_tiles(0, prebuilt_bg_row, 20, 1, prebuilt_row);
                prebuilt_ready = 0;
            }
            if (game.bridge_destroyed_flag)
            {
                clear_bridge_in_vram(game.destroyed_bridge_wy);
            }
        }
        flush_hud_vblank();
    }
}

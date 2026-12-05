/* src/debug/debug_menu.c - in-game debug menu (CFG_DEBUG builds only)
 *
 * SELECT opens / closes it; the game is paused while it is open.
 * The window layer is moved to the top of the screen (WY = 0): window rows
 * 0..3 still show the live HUD, rows 4..17 hold the menu (unused by the game).
 *
 *   row 4   DEBUG V<version>
 *   row 5   LV<level> SB<section block> LAG<lag frames>
 *   row 6+  one line per item: cursor, name, value
 *
 *   UP / DOWN       choose an item
 *   LEFT / RIGHT    change the value (WARP LEVEL: choose the level)
 *   A               toggle / change (WARP LEVEL: warp now and close)
 *   B / SELECT / START   close
 *
 * All rules live in cheats.c; this file is only the user interface.
 * C89 / SDCC style: declarations at the top of each block, no inline.
 */
#include <gb/gb.h>
#include <stdint.h>
#include "../game_logic.h"
#include "../version.h"
#include "../assets/hud_tiles.h"
#include "../assets/palettes.h"
#include "cheats.h"
#include "debug_font.h"
#include "debug_menu.h"

#if DEBUG_FONT_VRAM != HUD_TILE_VRAM_OFFSET + HUD_TILE_COUNT
#error "debug font must start right after the HUD tiles"
#endif
#if DEBUG_FONT_VRAM + DEBUG_FONT_COUNT > 128
#error "debug font does not fit into the BG-only tile slots"
#endif

/* main.c performance counter (dropped frames since power-on) */
extern uint16_t perf_lag_frames;

#define MENU_TITLE_ROW 4
#define MENU_INFO_ROW 5
#define MENU_FIRST_ROW 6

enum
{
    ITEM_GOD = 0,
    ITEM_GUARD,
    ITEM_AUTOPILOT,
    ITEM_INF_FUEL,
    ITEM_INF_LIVES,
    ITEM_FREEZE,
    ITEM_RAPID,
    ITEM_SLOWMO,
    ITEM_WARP,
    ITEM_MISSILE,
    ITEM_PLAYERS,
    ITEM_WATCH,
    ITEM_COUNT
};

static const char *const item_names[ITEM_COUNT] = {
    "GOD MODE", "BANK GUARD", "AUTOPILOT", "INF FUEL", "INF LIVES", "FREEZE FOES",
    "RAPID FIRE", "SLOW MOTION", "WARP LEVEL", "MISSILE", "PLAYERS", "WATCH MODE"};

static uint8_t menu_open;
static uint8_t cursor;
static uint8_t warp_level = 1;
static uint8_t line[20];

static uint8_t glyph(char c)
{
    if (c >= '0' && c <= '9')
    {
        return (uint8_t)(DEBUG_FONT_VRAM + 1U + (uint8_t)(c - '0'));
    }
    if (c >= 'A' && c <= 'Z')
    {
        return (uint8_t)(DEBUG_FONT_VRAM + 11U + (uint8_t)(c - 'A'));
    }
    switch (c)
    {
    case '<':
        return (uint8_t)(DEBUG_FONT_VRAM + 37U);
    case '>':
        return (uint8_t)(DEBUG_FONT_VRAM + 38U);
    case '-':
        return (uint8_t)(DEBUG_FONT_VRAM + 39U);
    case '.':
        return (uint8_t)(DEBUG_FONT_VRAM + 40U);
    case ':':
        return (uint8_t)(DEBUG_FONT_VRAM + 41U);
    case '/':
        return (uint8_t)(DEBUG_FONT_VRAM + 42U);
    case '+':
        return (uint8_t)(DEBUG_FONT_VRAM + 43U);
    case '=':
        return (uint8_t)(DEBUG_FONT_VRAM + 44U);
    default:
        return (uint8_t)DEBUG_FONT_VRAM; /* space */
    }
}

static void line_clear(void)
{
    uint8_t i;

    for (i = 0; i < 20; i++)
    {
        line[i] = (uint8_t)DEBUG_FONT_VRAM;
    }
}

/* writes s at column x, returns the column after it */
static uint8_t line_text(uint8_t x, const char *s)
{
    while (*s && x < 20)
    {
        line[x] = glyph(*s);
        x++;
        s++;
    }
    return x;
}

/* writes v with n digits (n <= 5, no division: SM83 has none) */
static uint8_t line_number(uint8_t x, uint16_t v, uint8_t n)
{
    static const uint16_t pow10[5] = {1U, 10U, 100U, 1000U, 10000U};
    uint8_t d;

    while (n > 0 && x < 20)
    {
        n--;
        d = 0;
        while (v >= pow10[n] && d < 9)
        {
            v = (uint16_t)(v - pow10[n]);
            d++;
        }
        line[x] = (uint8_t)(DEBUG_FONT_VRAM + 1U + d);
        x++;
    }
    return x;
}

static const char *on_off(uint8_t on)
{
    return on ? "ON" : "OFF";
}

static void draw_item(const GameState *g, uint8_t item)
{
    const char *v = "";
    uint8_t x;

    line_clear();
    if (item == cursor)
    {
        line[0] = glyph('>');
    }
    line_text(1, item_names[item]);
    switch (item)
    {
    case ITEM_GOD:
        v = on_off(CHEAT(g, CHEAT_GOD));
        break;
    case ITEM_GUARD:
        v = on_off(cheats_flags & DBG_BANK_GUARD);
        break;
    case ITEM_AUTOPILOT:
        v = on_off(cheats_flags & DBG_AUTOPILOT);
        break;
    case ITEM_INF_FUEL:
        v = on_off(CHEAT(g, CHEAT_INF_FUEL));
        break;
    case ITEM_INF_LIVES:
        v = on_off(CHEAT(g, CHEAT_INF_LIVES));
        break;
    case ITEM_FREEZE:
        v = on_off(CHEAT(g, CHEAT_FREEZE));
        break;
    case ITEM_RAPID:
        v = on_off(CHEAT(g, CHEAT_RAPID_FIRE));
        break;
    case ITEM_SLOWMO:
        v = (cheats_slowmo == SLOWMO_OFF) ? "OFF" : ((cheats_slowmo == SLOWMO_HALF) ? "1/2" : "1/4");
        break;
    case ITEM_WARP:
        x = line_text(14, "< ");
        x = line_number(x, warp_level, 2);
        line_text(x, " >");
        break;
    case ITEM_MISSILE:
        v = g->guided_missile ? "GUIDED" : "STRAIGHT";
        break;
    case ITEM_PLAYERS:
        v = (g->num_players == 2) ? "2P" : "1P";
        break;
    default: /* ITEM_WATCH */
        v = on_off(cheats_watch_on(g));
        break;
    }
    if (item != ITEM_WARP)
    {
        /* right-align the value in columns 12..19 */
        x = 0;
        while (v[x])
        {
            x++;
        }
        line_text((uint8_t)(20 - x), v);
    }
    set_win_tiles(0, (uint8_t)(MENU_FIRST_ROW + item), 20, 1, line);
}

static void draw_header(const GameState *g)
{
    uint8_t x;

    line_clear();
    x = line_text(1, "DEBUG V");
    line_text(x, GAME_VERSION_STRING);
    set_win_tiles(0, MENU_TITLE_ROW, 20, 1, line);

    line_clear();
    x = line_text(1, "LV");
    x = line_number(x, g->gen.level, 2);
    x = line_text(x, " SB");
    x = line_number(x, g->gen.section_block, 2);
    x = line_text(x, " LAG");
    line_number(x, perf_lag_frames, 5);
    set_win_tiles(0, MENU_INFO_ROW, 20, 1, line);
}

static void draw_all(const GameState *g)
{
    uint8_t i;

    draw_header(g);
    for (i = 0; i < ITEM_COUNT; i++)
    {
        draw_item(g, i);
    }
}

/* LEFT / RIGHT / A on the current item; dir = 0 left, 1 right / A */
static void change_item(GameState *g, uint8_t dir, uint8_t is_a)
{
    switch (cursor)
    {
    case ITEM_GOD:
        g->cheats ^= CHEAT_GOD;
        break;
    case ITEM_GUARD:
        cheats_flags ^= DBG_BANK_GUARD;
        break;
    case ITEM_AUTOPILOT:
        cheats_flags ^= DBG_AUTOPILOT;
        break;
    case ITEM_INF_FUEL:
        g->cheats ^= CHEAT_INF_FUEL;
        break;
    case ITEM_INF_LIVES:
        g->cheats ^= CHEAT_INF_LIVES;
        break;
    case ITEM_FREEZE:
        g->cheats ^= CHEAT_FREEZE;
        break;
    case ITEM_RAPID:
        g->cheats ^= CHEAT_RAPID_FIRE;
        break;
    case ITEM_SLOWMO:
        if (dir)
        {
            cheats_slowmo = (uint8_t)((cheats_slowmo == SLOWMO_QUARTER) ? SLOWMO_OFF : cheats_slowmo + 1);
        }
        else
        {
            cheats_slowmo = (uint8_t)((cheats_slowmo == SLOWMO_OFF) ? SLOWMO_QUARTER : cheats_slowmo - 1);
        }
        break;
    case ITEM_WARP:
        if (is_a)
        {
            cheats_warp(g, warp_level);
            menu_open = 0; /* closes: the warped section scrolls in */
        }
        else if (dir)
        {
            warp_level = (uint8_t)((warp_level >= 48) ? 1 : warp_level + 1);
        }
        else
        {
            warp_level = (uint8_t)((warp_level <= 1) ? 48 : warp_level - 1);
        }
        break;
    case ITEM_MISSILE:
        g->guided_missile ^= 1;
        break;
    case ITEM_PLAYERS:
        /* only between games (title / game over), like SELECT in Atari mode */
        if (g->attract || g->game_mode == MODE_GAME_OVER)
        {
            g->num_players = (uint8_t)((g->num_players == 1) ? 2 : 1);
            g->hud_dirty |= HUD_DIRTY_PLAYER;
        }
        break;
    default: /* ITEM_WATCH */
        cheats_set_watch(g, (uint8_t)!cheats_watch_on(g));
        break;
    }
}

void debug_menu_init(uint8_t cgb)
{
    uint8_t tile[16];
    uint8_t i;
    uint8_t r;
    const uint8_t *src = debug_font_data;

    /* 1 bpp -> 2 bpp: background colour 1 (plane 0 set), text colour 3 */
    for (i = 0; i < DEBUG_FONT_COUNT; i++)
    {
        for (r = 0; r < 8; r++)
        {
            tile[r << 1] = 0xFF;
            tile[(r << 1) + 1] = *src;
            src++;
        }
        set_bkg_data((uint8_t)(DEBUG_FONT_VRAM + i), 1, tile);
    }
    if (cgb)
    {
        for (i = 0; i < 20; i++)
        {
            line[i] = PAL_HUD_TEXT;
        }
        VBK_REG = 1;
        for (r = MENU_TITLE_ROW; r < MENU_FIRST_ROW + ITEM_COUNT; r++)
        {
            set_win_tiles(0, r, 20, 1, line);
        }
        VBK_REG = 0;
    }
    menu_open = 0;
    cursor = 0;
    warp_level = 1;
}

uint8_t debug_menu_update(GameState *g, uint8_t pad, uint8_t prev_pad)
{
    uint8_t edge = (uint8_t)(pad & (uint8_t)~prev_pad);
    uint8_t old;

    if (!menu_open)
    {
        if (!(edge & J_SELECT))
        {
            return 0;
        }
        menu_open = 1;
        warp_level = g->gen.level; /* LEFT / RIGHT from the current level */
        draw_all(g);
        NR51_REG = 0x00; /* mute while paused */
        WY_REG = 0;      /* window (HUD + menu) covers the whole screen */
        return 1;
    }

    if (edge & (J_B | J_SELECT | J_START))
    {
        menu_open = 0;
    }
    else if (edge & (J_UP | J_DOWN))
    {
        old = cursor;
        if (edge & J_UP)
        {
            cursor = (uint8_t)((cursor == 0) ? ITEM_COUNT - 1 : cursor - 1);
        }
        else
        {
            cursor = (uint8_t)((cursor == ITEM_COUNT - 1) ? 0 : cursor + 1);
        }
        draw_item(g, old);
        draw_item(g, cursor);
    }
    else if (edge & (J_LEFT | J_RIGHT | J_A))
    {
        change_item(g, (uint8_t)((edge & J_LEFT) ? 0 : 1), (uint8_t)((edge & J_A) ? 1 : 0));
        if (menu_open)
        {
            /* one change can affect several lines (WATCH MODE preset) */
            draw_all(g);
        }
    }

    if (!menu_open)
    {
        WY_REG = VIEWPORT_HEIGHT;
        NR51_REG = 0xFF;
    }
    return 1;
}

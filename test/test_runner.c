/* test/test_runner.c - host-side regression tests (run with `make test`).
 *
 * The production sources are #included directly so static helpers can be
 * unit-tested. Compiled with: -std=c89 -pedantic -Wall -Wextra -Werror
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/river_gen.c"
#include "../src/river_map.c"
#include "../src/game_logic.c"
#include "../src/debug/cheats.c"

/* Frozen reference generator (test/reference/river_gen_ref.c, symbols renamed) */
void ref_init_new_game(RiverGenState *s);
void ref_restart_section(RiverGenState *s);
void ref_on_player_crash(RiverGenState *s, uint8_t bottom_bright, uint8_t top_bright, uint8_t top_is_road);
void ref_next_block(RiverGenState *s, RiverBlock *out);
uint8_t ref_row_width(uint8_t prev_id, uint8_t cur_id, uint8_t y);
/* Frozen Stage 8 tile-row builder (test/reference/river_map_ref.c) */
void ref_build_tile_row(const RiverBlock *b, uint8_t tr, uint8_t out_tiles[20]);

static int failures = 0;

#define CHECK(cond, msg)                                                      \
    do                                                                        \
    {                                                                         \
        if (!(cond))                                                          \
        {                                                                     \
            printf("  FAIL %s:%d: %s  [%s]\n", __FILE__, __LINE__, msg, #cond); \
            failures++;                                                       \
        }                                                                     \
    } while (0)

static uint32_t lcg_state = 12345u;
static uint32_t lcg(void)
{
    lcg_state = lcg_state * 1103515245u + 12345u;
    return (lcg_state >> 16) & 0x7FFF;
}

static const char *obj_name(uint8_t t)
{
    static const char *names[11] = {"NONE", "EXPL1", "EXPL2", "EXPL3", "PLANE", "HELI0",
                                    "HELI1", "SHIP", "BRIDGE", "HOUSE", "FUEL"};
    return (t <= 10) ? names[t] : "?";
}

static void step_n(GameState *g, uint16_t n, uint8_t joy)
{
    uint16_t i;
    for (i = 0; i < n; i++)
    {
        game_step_frame(g, joy, 0);
    }
}

/* ------------------------------------------------------------------ */
static void test_reference_equivalence(void)
{
    RiverGenState a, b;
    RiverBlock x, y;
    long i;
    unsigned p, q, r;

    printf("[1] river_gen.c vs frozen reference (3,000,000 blocks + random crashes)\n");
    for (p = 0; p < 16; p++)
        for (q = 0; q < 16; q++)
            for (r = 0; r < 16; r++)
                CHECK(river_row_width((uint8_t)p, (uint8_t)q, (uint8_t)r) == ref_row_width((uint8_t)p, (uint8_t)q, (uint8_t)r),
                      "river_row_width mismatch");

    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    river_gen_init_new_game(&a);
    ref_init_new_game(&b);
    for (i = 0; i < 3000000L; i++)
    {
        river_gen_next_block(&a, &x);
        ref_next_block(&b, &y);
        if (memcmp(&a, &b, sizeof a) != 0 || memcmp(&x, &y, sizeof x) != 0)
        {
            printf("  FAIL: generator diverged at block %ld\n", i);
            failures++;
            return;
        }
        if ((lcg() & 63) == 0)
        {
            p = lcg() & 1;
            q = lcg() & 1;
            r = lcg() & 1;
            river_gen_on_player_crash(&a, (uint8_t)p, (uint8_t)q, (uint8_t)r);
            ref_on_player_crash(&b, (uint8_t)p, (uint8_t)q, (uint8_t)r);
            river_gen_restart_section(&a);
            ref_restart_section(&b);
            if (memcmp(&a, &b, sizeof a) != 0)
            {
                printf("  FAIL: crash/restart diverged at block %ld\n", i);
                failures++;
                return;
            }
        }
    }
    printf("  ok (final level %u)\n", (unsigned)a.level);
}

/* ------------------------------------------------------------------ */
static void test_golden_blocks(void)
{
    static const uint8_t exp_sb[5] = {16, 16, 15, 15, 14};
    static const uint8_t exp_bp[5] = {2, 1, 2, 1, 2};
    static const uint8_t exp_t[5] = {OBJ_HOUSE, OBJ_SHIP, OBJ_FUEL, OBJ_HELI0, OBJ_FUEL};
    static const uint8_t exp_x[5] = {18, 71, 91, 66, 81};
    static const uint8_t exp_sz[5] = {2, 2, 1, 1, 1};
    RiverGenState s;
    RiverBlock b;
    uint8_t i;
    long guard;
    uint8_t island_hi = 0, island_lo = 0;

    printf("[2] Golden values from Technical.md section 5\n");
    river_gen_init_new_game(&s);
    for (i = 0; i < 5; i++)
    {
        river_gen_next_block(&s, &b);
        printf("  sb=%2u bp=%u: %-6s x=%3u (%ux, dir=%u)\n", (unsigned)s.section_block, (unsigned)s.block_part,
               obj_name(b.obj_type), (unsigned)b.obj_x, (unsigned)b.obj_size, (unsigned)b.obj_dir);
        CHECK(s.section_block == exp_sb[i] && s.block_part == exp_bp[i], "sb/bp sequence");
        CHECK(b.obj_type == exp_t[i] && b.obj_x == exp_x[i] && b.obj_size == exp_sz[i] && b.obj_dir == 0, "object");
    }

    /* advance to the first level-2 block */
    for (guard = 0; guard < 100 && s.level == 1; guard++)
    {
        river_gen_next_block(&s, &b);
    }
    printf("  level 2 starts: sb=%u bp=%u prev=%u cur=%u %s x=%u\n", (unsigned)s.section_block, (unsigned)s.block_part,
           (unsigned)b.prev_pat_id, (unsigned)b.cur_pat_id, obj_name(b.obj_type), (unsigned)b.obj_x);
    CHECK(s.level == 2 && s.section_block == 16 && s.block_part == 2, "level 2 start position");
    CHECK(b.prev_pat_id == 12 && b.cur_pat_id == 8, "level 2 first transition 12 -> 8");
    CHECK(b.obj_type == OBJ_HOUSE && b.obj_x == 124, "level 2 first house x=124");
    for (guard = 0; guard < 40 && s.level == 2; guard++)
    {
        river_gen_next_block(&s, &b);
        if (s.level == 2 && b.is_island)
        {
            if (s.section_block == 10 || s.section_block == 11)
                island_hi = 1;
            if (s.section_block >= 4 && s.section_block <= 6)
                island_lo = 1;
        }
    }
    CHECK(island_hi && island_lo, "level 2 islands at sb=11..10 and sb=6..4");
}

/* ------------------------------------------------------------------ */
static void test_tile_mapping(void)
{
    RiverBlock b;
    uint8_t prev, cur, isl, tr, tc, ok = 1, same = 1;
    uint8_t out[20];
    uint8_t ref[20];

    printf("[3] river_build_tile_row: all 450 shapes x 4 rows identical to the Stage 8 reference\n");
    memset(&b, 0, sizeof b);
    for (prev = 0; prev < 15; prev++)
        for (cur = 0; cur < 15; cur++)
            for (isl = 0; isl < 2; isl++)
            {
                b.prev_pat_id = prev;
                b.cur_pat_id = cur;
                b.is_island = isl;
                for (tr = 0; tr < 4; tr++)
                {
                    river_build_tile_row(&b, tr, out);
                    ref_build_tile_row(&b, tr, ref);
                    if (memcmp(out, ref, 20) != 0)
                    {
                        if (same)
                            printf("  first mismatch: prev=%u cur=%u island=%u tr=%u\n", (unsigned)prev, (unsigned)cur,
                                   (unsigned)isl, (unsigned)tr);
                        same = 0;
                    }
                    for (tc = 0; tc < 20; tc++)
                    {
                        if (out[tc] >= 28)
                            ok = 0;
                    }
                }
            }
    CHECK(same, "optimized tile rows differ from the reference");
    CHECK(ok, "tile index out of river range");
    b.is_road = 1;
    river_build_tile_row(&b, 2, out);
    CHECK(out[0] == BG_TILE_ROAD_BASE + 2 && out[9] == BG_TILE_BRIDGE_BASE + 2, "road/bridge row");
    CHECK(out[8] == BG_TILE_BRIDGE_L_BASE + 2 && out[10] == BG_TILE_BRIDGE_BASE + 2 &&
              out[11] == BG_TILE_BRIDGE_R_BASE + 2 && out[19] == BG_TILE_ROAD_BASE + 2,
          "bridge end columns 8 / 11");
    CHECK(BG_TILE_BRIDGE_R_BASE + 3 < BG_TILE_COUNT, "bridge tiles inside BG_TILE_COUNT");
    printf("  ok\n");
}

/* ------------------------------------------------------------------ */
static void test_scroll_in_and_fuel_needle(void)
{
    GameState g;

    printf("[4] Scroll-in baseline + 32-step fuel needle dirty flag\n");
    memset(&g, 0, sizeof g);
    g.num_players = 1;
    game_init(&g);
    step_n(&g, 79, 0);
    printf("  after 79 frames: mode=%u world_y=%u lives=%u level=%u\n", (unsigned)g.game_mode,
           (unsigned)g.world_y, (unsigned)g.lives, (unsigned)g.gen.level);
    CHECK(g.game_mode == MODE_INTRO_SCROLL, "mode 48 after scroll-in");
    CHECK(g.world_y == 158, "starting road under the jet (world_y 158)");
    CHECK(g.lives == 3 && g.gen.level == 1, "lives 3 / level 1");

    game_step_frame(&g, J_UP, 0); /* launch */
    CHECK(g.game_mode == MODE_RUNNING, "launch");
    step_n(&g, 30, 0); /* nothing new can reach the jet in 30 frames */
    CHECK(g.game_mode == MODE_RUNNING, "jet survives take-off from the starting bridge");

    g.fuel_hi = 0xF8;
    g.fuel_lo = 0x10;
    g.hud_dirty = 0;
    game_step_frame(&g, 0, 0);
    CHECK(g.fuel_hi == 0xF7, "fuel drained one step");
    CHECK((g.hud_dirty & HUD_DIRTY_FUEL) != 0, "needle redraw requested at every fuel_hi>>3 step");
    printf("  ok\n");
}

/* ------------------------------------------------------------------ */
static void test_world_y_rebase(void)
{
    GameState g;
    uint16_t rel[NUM_ACTIVE_BLOCKS];
    uint8_t rows[NUM_ACTIVE_BLOCKS];
    uint8_t scy_before;
    uint8_t i;

    printf("[5] world_y rebase keeps all relative coordinates and BG ring rows\n");
    memset(&g, 0, sizeof g);
    g.num_players = 1;
    game_init(&g);
    g.game_mode = MODE_RUNNING;
    g.world_y = 0xBFFF;
    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        g.slots[i].world_y_bot = (uint16_t)(0xBFFF - 56 + 32 * i);
    }
    g.destroyed_bridge_wy = g.slots[2].world_y_bot;
    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        rel[i] = (uint16_t)(g.slots[i].world_y_bot - g.world_y);
        rows[i] = (uint8_t)((g.slots[i].world_y_bot >> 3) & 31);
    }
    scy_before = (uint8_t)g.world_y;

    rebase_world(&g);

    CHECK(g.world_y == 0x3FFF, "world_y moved down by 0x8000");
    CHECK((uint8_t)g.world_y == scy_before, "SCY low byte unchanged");
    CHECK(g.destroyed_bridge_wy == g.slots[2].world_y_bot, "bridge wy rebased");
    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        CHECK((uint16_t)(g.slots[i].world_y_bot - g.world_y) == rel[i], "slot relative position");
        CHECK((uint8_t)((g.slots[i].world_y_bot >> 3) & 31) == rows[i], "BG ring row unchanged");
    }

    /* advance_scroll() triggers the rebase by itself */
    g.world_y = 0xBFFF;
    for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
    {
        g.slots[i].world_y_bot = (uint16_t)(0xBFFF - 56 + 32 * i);
    }
    g.speed_y = 254;
    advance_scroll(&g);
    CHECK(g.world_y < WORLD_Y_REBASE_AT && g.world_y >= 0x4000, "advance_scroll rebases at 0xC000");
    printf("  ok (world_y now 0x%04X)\n", (unsigned)g.world_y);
}

/* ------------------------------------------------------------------ */
static void test_scoring(void)
{
    GameState g;
    static const uint8_t s1[6] = {0, 0, 0, 9, 9, 0};
    static const uint8_t e1[6] = {0, 0, 1, 0, 2, 0};
    static const uint8_t s2[6] = {0, 0, 9, 9, 9, 0};
    static const uint8_t s3[6] = {9, 9, 9, 9, 9, 0};
    uint8_t i, all_bang = 1;

    printf("[6] Scoring, bonus life and Atari MaxOut (!!!!!!)\n");
    memset(&g, 0, sizeof g);
    g.num_players = 1;
    game_init(&g);

    memcpy(g.score_digits, s1, 6);
    add_score_tens(&g, 3);
    CHECK(memcmp(g.score_digits, e1, 6) == 0, "990 + 30 = 1020");

    memcpy(g.score_digits, s2, 6);
    g.lives = 3;
    add_score_tens(&g, 50);
    CHECK(g.lives == 4 && (g.sfx_events & SFX_BONUS_LIFE), "bonus life at 10,000");

    memcpy(g.score_digits, s3, 6);
    g.game_mode = MODE_RUNNING;
    add_score_tens(&g, 50);
    for (i = 0; i < 6; i++)
    {
        if (g.score_digits[i] != SCORE_DIGIT_BANG)
            all_bang = 0;
    }
    CHECK(g.maxed_out && all_bang, "score shows !!!!!!");
    CHECK(g.game_mode == MODE_GAME_OVER && g.lives == 0, "MaxOut ends the game");
    add_score_tens(&g, 3);
    CHECK(g.score_digits[0] == SCORE_DIGIT_BANG, "no scoring after MaxOut");
    printf("  ok\n");
}

/* ------------------------------------------------------------------ */
static void kill_and_wait(GameState *g)
{
    trigger_player_death(g);
    step_n(g, 96, 0); /* explosion 223 -> 127 */
}

static void test_players(void)
{
    GameState g;

    printf("[7] 1-player lives / game over and 2-player alternation (SwapPlayers)\n");
    memset(&g, 0, sizeof g);
    g.num_players = 1;
    game_init(&g);
    step_n(&g, 79, 0);
    game_step_frame(&g, J_A, 0);
    kill_and_wait(&g);
    CHECK(g.game_mode == MODE_SCROLL_IN, "1P respawn");
    step_n(&g, 79, 0);
    CHECK(g.lives == 2, "1P life used on respawn");
    g.lives = 0;
    game_step_frame(&g, J_A, 0);
    kill_and_wait(&g);
    CHECK(g.game_mode == MODE_GAME_OVER, "1P game over at 0 lives");
    game_step_frame(&g, J_SELECT, 0);
    CHECK(g.num_players == 2, "SELECT on game over picks 2P");
    game_step_frame(&g, J_START, 0);
    CHECK(g.game_mode == MODE_SCROLL_IN && g.num_players == 2 && g.cur_player == 0, "START begins 2P game");

    step_n(&g, 79, 0);
    game_step_frame(&g, J_A, 0);
    g.score_digits[4] = 5; /* P1 scored 50 */
    kill_and_wait(&g);
    CHECK(g.cur_player == 1, "swap to player 2");
    CHECK(g.score_digits[4] == 0 && g.players[0].score_digits[4] == 5, "scores kept per player");
    step_n(&g, 79, 0);
    CHECK(g.lives == 3, "player 2 first spawn is free");
    game_step_frame(&g, J_A, 0);
    kill_and_wait(&g);
    CHECK(g.cur_player == 0 && g.score_digits[4] == 5, "swap back to player 1");
    step_n(&g, 79, 0);
    CHECK(g.lives == 2, "player 1 used a life");
    printf("  ok\n");
}

/* ------------------------------------------------------------------ */
static void test_attract(void)
{
    GameState g;

    printf("[8] Title state: SELECT = 1P/2P, START = begin\n");
    memset(&g, 0, sizeof g);
    game_boot(&g);
    step_n(&g, 79, 0);
    CHECK(g.attract && g.game_mode == MODE_INTRO_SCROLL, "title waits after scroll-in");
    game_step_frame(&g, J_A, 0);
    CHECK(g.game_mode == MODE_INTRO_SCROLL, "A does not start from title");
    game_step_frame(&g, J_SELECT, 0);
    CHECK(g.num_players == 2, "SELECT toggles players");
    game_step_frame(&g, J_START, 0);
    CHECK(!g.attract && g.game_mode == MODE_SCROLL_IN, "START begins");
    printf("  ok\n");
}

/* ------------------------------------------------------------------ */
static void check_invariants(const GameState *g, long f)
{
    uint8_t i;
    static int reported = 0;
    int bad = 0;

    for (i = 0; i + 1 < NUM_ACTIVE_BLOCKS; i++)
    {
        if ((uint16_t)(g->slots[i + 1].world_y_bot - g->slots[i].world_y_bot) != BLOCK_HEIGHT)
            bad = 1;
    }
    if (g->world_y >= WORLD_Y_REBASE_AT)
        bad = 2;
    if (g->player_x > 152 || g->lives > 9 || g->gen.level < 1 || g->gen.level > 48)
        bad = 3;
    if (g->speed_y < 64 && g->game_mode == MODE_RUNNING)
        bad = 4;
    if (bad && reported < 5)
    {
        printf("  FAIL invariant %d at frame %ld (world_y=%u mode=%u)\n", bad, f, (unsigned)g->world_y,
               (unsigned)g->game_mode);
        reported++;
        failures++;
    }
}

static void test_soak(void)
{
    GameState g;
    long f;
    uint8_t joy, prev = 0;
    uint8_t max_level = 0;
    long games = 0;

    printf("[9] Soak: 400,000 frames of random input (1P/2P, restarts)\n");
    memset(&g, 0, sizeof g);
    game_boot(&g);
    for (f = 0; f < 400000L; f++)
    {
        joy = (uint8_t)(lcg() & 0x3F);
        if ((lcg() & 255) == 0)
            joy |= J_START;
        if ((lcg() & 511) == 0)
            joy |= J_SELECT;
        if (g.game_mode == MODE_GAME_OVER && (joy & J_START) && !(prev & J_START))
            games++;
        game_step_frame(&g, joy, prev);
        prev = joy;
        g.hud_dirty = 0;
        g.new_block_pending = 0;
        g.full_redraw_needed = 0;
        check_invariants(&g, f);
        if (g.gen.level > max_level)
            max_level = g.gen.level;
    }
    printf("  ok (games restarted: %ld, max level reached: %u)\n", games, (unsigned)max_level);
}

/* ------------------------------------------------------------------ */
static void test_autopilot(void)
{
    GameState g;
    long f;
    uint8_t joy, prev = 0;
    uint8_t max_level = 1;
    uint16_t deaths = 0;
    uint8_t was_running = 0;

    printf("[10] Autopilot (stay centred, keep firing) must get past the first bridge\n");
    memset(&g, 0, sizeof g);
    g.num_players = 1;
    game_init(&g);
    for (f = 0; f < 6000L && g.game_mode != MODE_GAME_OVER; f++)
    {
        joy = 0;
        if (g.player_x + 4 < 78)
            joy |= J_RIGHT;
        else if (g.player_x + 4 > 82)
            joy |= J_LEFT;
        if (!g.missile_active && !(prev & J_A))
            joy |= J_A;
        game_step_frame(&g, joy, prev);
        prev = joy;
        if (was_running && g.game_mode != MODE_RUNNING)
            deaths++;
        was_running = (uint8_t)(g.game_mode == MODE_RUNNING);
        if (g.gen.level > max_level)
            max_level = g.gen.level;
    }
    printf("  frames=%ld level=%u (max %u) deaths=%u score digits=%u %u %u %u %u %u\n", f,
           (unsigned)g.gen.level, (unsigned)max_level, (unsigned)deaths, (unsigned)g.score_digits[0],
           (unsigned)g.score_digits[1], (unsigned)g.score_digits[2], (unsigned)g.score_digits[3],
           (unsigned)g.score_digits[4], (unsigned)g.score_digits[5]);
    CHECK(max_level >= 2, "autopilot reaches level 2");
}

/* ------------------------------------------------------------------ */
/* Runs n frames the way main.c does with the debug code: joypad filtered by
 * cheats_input(), slow motion via cheats_step_due(). Returns deaths. */
static uint16_t run_debug(GameState *g, long n, uint8_t user_joy, uint8_t *max_level)
{
    long f;
    uint8_t joy;
    static uint8_t prev = 0;
    uint16_t deaths = 0;

    for (f = 0; f < n; f++)
    {
        joy = cheats_input(g, user_joy);
        if (cheats_step_due())
        {
            game_step_frame(g, joy, prev);
            if (g->game_mode == MODE_EXPLODING)
                deaths++;
        }
        prev = joy;
        g->hud_dirty = 0;
        g->new_block_pending = 0;
        g->full_redraw_needed = 0;
        check_invariants(g, f);
        if (g->gen.level > *max_level)
            *max_level = g->gen.level;
    }
    return deaths;
}

static void test_cheats(void)
{
    GameState g;
    RiverGenState s;
    RiverBlock b;
    uint8_t max_level = 0;
    uint16_t deaths;
    uint8_t i;
    uint8_t xs[NUM_ACTIVE_BLOCKS];
    uint8_t moved;
    long f;
    uint8_t lowest_fuel;
    uint32_t score;

    printf("[11] Debug cheats: watch mode, warp, infinite fuel / lives, freeze, select filter\n");

    /* SELECT never reaches the game in debug builds (it opens the menu) */
    memset(&g, 0, sizeof g);
    game_boot(&g);
    cheats_init(&g);
    CHECK(g.pre_collision_hook != 0 && g.cheats == 0, "cheats_init installs the hook, no cheats");
    CHECK(cheats_input(&g, J_SELECT | J_A) == J_A, "SELECT is filtered out");

    /* WATCH MODE from the title screen: autopilot starts the game and flies
     * through the levels without a single death. */
    cheats_set_watch(&g, 1);
    CHECK(cheats_watch_on(&g), "watch preset on");
    deaths = run_debug(&g, 60000L, 0, &max_level);
    score = 0;
    for (i = 0; i < 6; i++)
        score = score * 10u + g.score_digits[i];
    printf("  watch mode 60,000 frames: level=%u (max %u) deaths=%u lives=%u score=%lu fuel=%u\n",
           (unsigned)g.gen.level, (unsigned)max_level, (unsigned)deaths, (unsigned)g.lives,
           (unsigned long)score, (unsigned)g.fuel_hi);
    CHECK(!g.attract && g.game_mode != MODE_GAME_OVER, "autopilot started the game");
    CHECK(deaths == 0, "no deaths in watch mode");
    CHECK(max_level >= 8, "watch mode makes level progress");
    CHECK(score > 0, "ramming / shooting scores");
    CHECK(g.lives >= CFG_START_LIVES, "no jet used (bonus jets only)");
    cheats_set_watch(&g, 0);
    CHECK(!cheats_watch_on(&g) && g.cheats == 0 && cheats_flags == 0, "watch preset off");

    /* Bank guard + autopilot WITHOUT god mode: must not crash into the banks
     * (enemies may still kill it), so it should get further than test [10]. */
    memset(&g, 0, sizeof g);
    g.num_players = 1;
    game_init(&g);
    cheats_init(&g);
    cheats_flags = DBG_BANK_GUARD | DBG_AUTOPILOT;
    g.cheats = CHEAT_INF_LIVES;
    max_level = 0;
    deaths = run_debug(&g, 30000L, 0, &max_level);
    printf("  guard+autopilot+inf lives (no god) 30,000 frames: max level %u, deaths=%u, lives=%u\n",
           (unsigned)max_level, (unsigned)deaths, (unsigned)g.lives);
    CHECK(deaths > 0 && g.lives >= CFG_START_LIVES && g.game_mode != MODE_GAME_OVER, "infinite lives");
    CHECK(max_level >= 5, "guarded autopilot progresses");

    /* Warp to level 2: generator state identical to flying there */
    memset(&g, 0, sizeof g);
    game_boot(&g);
    cheats_init(&g);
    cheats_warp(&g, 2);
    CHECK(!g.attract && g.gen.level == 2 && g.game_mode == MODE_SCROLL_IN, "warp starts level 2");
    s = g.gen;
    river_gen_restart_section(&s);
    river_gen_next_block(&s, &b);
    CHECK(b.prev_pat_id == 12 && b.cur_pat_id == 8 && b.obj_type == OBJ_HOUSE && b.obj_x == 124,
          "warped level 2 = golden level 2 start");
    step_n(&g, 80, 0);
    CHECK(g.game_mode == MODE_INTRO_SCROLL && g.lives == CFG_START_LIVES, "warp costs no jet");
    for (i = 3; i <= 48; i++)
    {
        cheats_warp(&g, i);
        if (g.gen.level != i)
            break;
    }
    CHECK(i == 49, "warp reaches every level 1..48");
    cheats_warp(&g, 0);
    CHECK(g.gen.level == 48, "invalid warp target ignored");

    /* Infinite fuel (+ god so nothing else stops the test) */
    memset(&g, 0, sizeof g);
    g.num_players = 1;
    game_init(&g);
    cheats_init(&g);
    g.cheats = CHEAT_INF_FUEL | CHEAT_GOD;
    step_n(&g, 80, J_UP);
    lowest_fuel = 0xFF;
    for (f = 0; f < 5000L; f++)
    {
        game_step_frame(&g, 0, 0);
        if (g.fuel_hi < lowest_fuel)
            lowest_fuel = g.fuel_hi;
    }
    CHECK(lowest_fuel == 0xFF && g.game_mode == MODE_RUNNING, "infinite fuel keeps the tank full");

    /* God mode without infinite fuel: empty tank is harmless */
    g.cheats = CHEAT_GOD;
    for (f = 0; f < 5000L; f++)
        game_step_frame(&g, 0, 0);
    CHECK(g.fuel_hi == 0 && g.game_mode == MODE_RUNNING, "god mode glides on an empty tank");

    /* Freeze: no enemy moves (level 5 has moving ships, helicopters and planes) */
    memset(&g, 0, sizeof g);
    g.num_players = 1;
    game_init(&g);
    cheats_init(&g);
    cheats_warp(&g, 5);
    g.cheats = CHEAT_FREEZE | CHEAT_GOD | CHEAT_INF_FUEL;
    step_n(&g, 80, J_UP);
    moved = 0;
    for (f = 0; f < 600L; f++)
    {
        for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
            xs[i] = g.slots[i].blk.obj_x;
        game_step_frame(&g, 0, 0);
        if (!g.new_block_pending) /* no slot shift this frame: compare */
        {
            for (i = 0; i < NUM_ACTIVE_BLOCKS; i++)
                if (g.slots[i].blk.obj_x != xs[i])
                    moved = 1;
        }
        g.new_block_pending = 0;
    }
    CHECK(!moved, "freeze stops all enemies");

    /* Rapid fire: the missile covers the screen in half the frames */
    memset(&g, 0, sizeof g);
    g.num_players = 1;
    game_init(&g);
    cheats_init(&g);
    step_n(&g, 80, J_UP);
    g.cheats = CHEAT_RAPID_FIRE | CHEAT_GOD | CHEAT_INF_FUEL;
    game_step_frame(&g, J_A, 0);
    CHECK(g.missile_active && g.missile_y == JET_SCREEN_Y - 4, "missile fired");
    game_step_frame(&g, 0, J_A);
    CHECK(!g.missile_active || g.missile_y == JET_SCREEN_Y - 4 - CFG_RAPID_MISSILE_SPEED, "fast missile");

    /* Slow motion */
    cheats_slowmo = SLOWMO_QUARTER;
    moved = 0;
    for (i = 0; i < 8; i++)
        moved = (uint8_t)(moved + cheats_step_due());
    CHECK(moved == 2, "quarter speed runs 2 of 8 frames");
    cheats_slowmo = SLOWMO_OFF;

    printf("  ok\n");
}

int main(void)
{
    printf("River Raid GB host tests\n");
    test_reference_equivalence();
    test_golden_blocks();
    test_tile_mapping();
    test_scroll_in_and_fuel_needle();
    test_world_y_rebase();
    test_scoring();
    test_players();
    test_attract();
    test_soak();
    test_autopilot();
    test_cheats();
    if (failures)
    {
        printf("\n%d FAILURE(S)\n", failures);
        return 1;
    }
    printf("\nALL TESTS PASSED\n");
    return 0;
}

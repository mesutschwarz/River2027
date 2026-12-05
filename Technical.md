# AGENT_HANDOFF_SPEC: River Raid (Atari 2600 -> Game Boy / GBDK-2020)

> **Target Reader:** Autonomous coding agent continuing this project.
> **Topic:** Faithful C89/SDCC port of Carol Shaw’s _River Raid_ (Atari 2600, Activision, 1982) to Nintendo Game Boy (`DMG`, extensible to `CGB`) using **GBDK-2020**, preserving 100% of original PRNG, level generation, spawning, and gameplay logic while adhering to SM83 CPU and Game Boy PPU constraints.
> **Primary Source Reference:** Thomas Jentzsch’s annotated 6502 disassembly (`input_file_0.txt`, v0.9).

---

## 1. Session Chronology & Completed Stages

The project has already completed **8 engineering stages** with host-side C/Python verification against the 6502 source (Stage 9 below was added later, see `CHANGELOG.md` / `docs/DEVLOG.md` for everything after Stage 8):

1. **Stage 1 — PRNG & Section Checkpointing Extraction**
   - Identified and isolated the two distinct LFSRs (`NextRandom16` vs. 8-bit `random`).
   - Verified `NextRandom16` period (`57,337` states from seed `0x14, 0xA8`) and `SaveSection` / `LooseJet` two-deep checkpointing (`Save` / `Save2`) plus level `1..48` (`47 <-> 48` wrap).
2. **Stage 2 — River Geometry & Island State Machine**
   - Decoded `.setBlockVars` → `.contPage1`, `PF_State` (`0x00 -> 0x40 -> 0xC0 -> 0x80 -> 0x00`), `section_block == 2` pre-bridge island closure, and `valley_width` gating (`level < 5`).
   - Proved mathematically and verified across all **450** `(prev_pat_id, cur_pat_id, is_island)` pairs (`0` mismatches) that Atari’s split `$FC`/`$FD` ROM playfield tables reduce to `river_row_width(prev_id, cur_id, y)`.
3. **Stage 3 — Object Spawning, `CalcPosX` Inversion & Enemy AI**
   - Traced `.skipRoad` → `.endNewShape` with exact 6502 Carry flags (`C=0` / `C=1`) to recover direct `0..159` left-edge pixel X coordinates (bypassing Atari coarse delay + `HMP1` fine offset).
   - Verified `2,000` generated half-blocks across levels `1..48+`: all spawned X coordinates remain in `7..143`.
   - Extracted `.loopEnemies` rules (level 1 freeze, plane wrap `1 px/frame`, ship/heli `ENEMY_MOVE_FLAG` activation every 16 frames, `1 px/2 frames` movement, `PATROL_FLAG` bank bounce).
4. **Stage 4 — Verified C99 Reference Generator**
   - Implemented `river_gen.h/.c` and validated `2,000` consecutive generated blocks against the 6502-exact Python simulator (`0` mismatches).
5. **Stage 5 — 8×8 Tile Compression & Game Boy Grid Mapping**
   - Computed all `450 × 4 = 1,800` tile rows; proved the entire riverbank/island geometry requires exactly **28 unique 8×8 tiles**, mapped in `O(1)` via `PAT_TO_TILE[256]`.
   - Defined `WY_REG = 112` Window HUD split (`160×112` viewport, `160×32` HUD) and `SCY` ring-buffer scrolling math.
6. **Stage 6 — Gameplay Parity Extraction & Initial GBDK Build**
   - Extracted jet physics, `speed_y` cruise-return (`128`), missile logic, fuel drain/refuel, scoring/bonus lives, `game_mode` timing, and interlaced sprite bitmaps.
   - **Critical 6502 discovery**: `.setBlockVars` (`LDA #3-1; DEC; BMI`) executes **2** iterations/frame (max `2 px/frame`, NOT `3`), so `79` frames of `MODE_SCROLL_IN` (`127 -> 48` at `speed_y = 254`) advance `158` scanlines, placing the starting road (`wy = 160`) at `world_y = 158` under the jet.
7. **Stage 7 — SM83 Performance & Control Remediation**
   - User reported initial GBDK build ran very slowly, flickered constantly, and had clunky controls.
   - Diagnosed and fixed:
     - Reversed loop order (CPU work was running _after_ `wait_vbl_done()`, blowing the 10-scanline VBlank budget and causing OAM DMA 1-frame desync).
     - Eliminated `uint32_t` `% 10` / `/= 10` in HUD rendering (replaced with `score_digits[6]` BCD array and `hud_dirty` bitmask).
     - Replaced `80`-byte/480-byte VBlank block writes with **1-row-per-frame (`20` bytes)** prebuilt streaming + `DISPLAY_OFF` full redraw on respawn.
     - Fixed `VBL_IFLAG` (`add_VBL` restores `SHOW_SPRITES`, `LYC=112` `HIDE_SPRITES`).
     - Fixed Left-turn `+1 px` visual cancel bug in `render_sprites()`, enabled `guided_missile = 1` default, set takeoff `speed_y = 128`, and added `CRISP_GB_CONTROLS = 1`.
8. **Stage 8 — Editable Asset Separation, Strict C89/SDCC Compliance & Atari-Faithful HUD**
   - Removed `static inline` from headers; moved `river_build_tile_row()` to `src/river_map.c`; moved all variable declarations to top of C blocks.
   - Separated all 2bpp tile arrays into `src/assets/{bg_tiles,hud_tiles,sprite_tiles}.{h,c}` with symbolic tile IDs.
   - Replaced placeholder HUD gauge with exact `5×2` boxed `E | 1/2 | F` gauge from Atari `FuelTab0..4` + 32-step composited needle + 6-tile copyright from `Copyright0..5`.
   - Verified compilation of **all `.c` files** under `gcc -std=c89 -pedantic -Wall -Wextra -Werror` against a mock `<gb/gb.h>` and passed the `1,200`-frame simulation test (`level=2 world_y=1093 score=001310 lives=2`).
9. **Stage 9 (v0.13.0) — Configuration File & Developer Tools** — see [section 6](#6-stage-9-v0130--configuration-file--developer-tools).

---

## 2. Current File Architecture & Module Contracts

> Stage 8 snapshot. Current tree: `README.md` section 5.1. Since then:
> `src/config.h` (all `CFG_*` settings), `src/sound.c`, `src/debug/`
> (developer tools), generated assets per theme in `src/assets/<theme>/`.

```text
river_raid_gb/
├── Makefile
└── src/
    ├── main.c                  # GBDK hardware init, ISRs, active/VBlank loop, HUD & OAM
    ├── river_gen.h / .c        # Hardware-independent PRNG, island machine, spawning
    ├── river_map.h / .c        # PAT_TO_TILE[256], river_build_tile_row()
    ├── game_logic.h / .c       # Hardware-independent simulation step (60 Hz)
    └── assets/
        ├── bg_tiles.h / .c     # 36 BG tiles (28 river/island + 4 road + 4 bridge)
        ├── hud_tiles.h / .c    # 30 HUD tiles (10 digits + blank + border + 10 gauge + 2 needle bufs + 6 copyright)
        └── sprite_tiles.h / .c # 21 OAM sprite tiles (8x8 mode)
```

### Key Data Structures & Interfaces

1. **`RiverGenState` / `RiverBlock` (`src/river_gen.h`)**
   - Pure C, zero GBDK dependencies.
   - `river_gen_next_block(RiverGenState *s, RiverBlock *out)` advances the 16-bit PRNG once per call and fills `out`.
   - **Carry-adjusted constants preserved from 6502 (DO NOT "simplify" without verifying)**:
     - Enemy probability threshold: `(63 - level) << 1` (from `64 - level - 1`, `C=0`).
     - Straight house X: `(random_lo & 0x1F) + 9`, `if (x >= 25) x += 93` (`C=1` on both `ADC #8` and `ADC #92`).
     - Straight object X: `(random_lo & 0x3F) + 46 + valley_width` (`C=1` on `ADC #45`).
     - Winding object X right-side offset: `- 9 - (obj_type != OBJ_FUEL ? 1 : 0) - valley_width - (obj_size == 2 ? 10 : 0)` (`CPY #ID_FUEL` sets `C=0` for non-fuel, `C=1` for fuel before `SBC #9`).
     - Rollback quirk in `river_gen_on_player_crash`: `if (--lvl == 46) lvl = 48;` preserves exact 6502 behavior.

2. **`river_build_tile_row(const RiverBlock *b, uint8_t tr, uint8_t out_tiles[20])` (`src/river_map.c`)**
   - `tr` is bottom-to-top tile row index within the 32-px half-block (`tr = 0` is `wy + 0..7`, `tr = 3` is `wy + 24..31`).
   - Within each 8×8 tile, `w[0..3]` correspond to double-lines `4*tr + 3` down to `4*tr + 0` (top-to-bottom).
   - Evaluates left half `tc = 0..9` (`cL = 2*tc`) and mirrors onto `19 - tc`.
   - `PAT_TO_TILE[256]` maps the 8-bit 4-row pattern code to `bg_tile_data` indices `0..27`. Unused codes contain `0x00`.

3. **`GameState` (`src/game_logic.h`)**
   - Coordinate convention:
     - `world_y`: upward world coordinate (in scanlines) of the **bottom** of the `112`-px river viewport (`screen_y = 111`). Increments as jet flies up.
     - `slots[0..5]`: 6 rolling `ActiveBlock`s (`32` px each). `slots[i].world_y_bot` is the bottom world Y of slot `i`.
     - World-to-screen Y conversion: `screen_y = (VIEWPORT_HEIGHT - 1) - (wy - world_y)`.
     - Jet occupies `JET_SCREEN_Y = 92` (bottom), `JET_HEIGHT = 13`, `JET_WIDTH = 8`, hitbox X `[player_x + 1, player_x + 7)`.
     - Entity base world Y: `ent_bot = b_bot + 4` (aligns entities above the bottom edge of a 32-px block).
   - `hud_dirty` bitmask:
     - `0x01`: `score_digits[6]` changed.
     - `0x02`: `fuel_hi >> 3` changed (32-step needle moved).
     - `0x04`: `lives` changed.
   - `new_block_pending` / `full_redraw_needed` / `bridge_destroyed_flag`: IPC flags consumed by `main.c`.
   - Stage 9: `cheats` (`CHEAT_*` bits) and `pre_collision_hook`, both `0` in normal play (see section 6).

4. **`main.c` Hardware Loop & Timing Contract**
   - **Phase A (Active Scanlines `0..143`, before `wait_vbl_done()`)**:
     1. `joy = joypad()`, `game_step_frame(&game, joy, prev_joy)`.
     2. Latch `new_block_pending` into `stream_blk` / `stream_wy`, reset `stream_tr = 0`.
     3. If `!prebuilt_ready && stream_tr < 4`: compute 1 row (`river_build_tile_row`) into `prebuilt_row[20]`, set `prebuilt_bg_row = wy_to_bg_row(stream_wy, stream_tr)`, `prebuilt_ready = 1`, `stream_tr++`.
     4. `prepare_hud_buffers()` (formats `hud_score_buf[6]` and composites 16+16 bytes `needle_tile_top/bot` in RAM if `hud_dirty`).
     5. `render_sprites()` (writes `shadow_OAM` via `set_sprite_tile`/`set_sprite_prop`/`move_sprite`; clears only `[spr .. prev_spr_count - 1]`).
   - **Phase B (`wait_vbl_done()`)**:
     - Hardware VBlank ISR runs GBDK OAM DMA (uploading `shadow_OAM` updated in Phase A) and `vbl_restore_isr()` (`SHOW_SPRITES`).
   - **Phase C (Inside VBlank, immediately after `wait_vbl_done()`)**:
     - `SCY_REG = (uint8_t)(0U - (uint8_t)game.world_y);`
     - `BGP_REG = (game.bridge_flash & 1) ? 0x1B : 0xE4;`
     - If `full_redraw_needed`: calls `draw_all_slots_lcd_off()` (`DISPLAY_OFF`, writes all 6×4 rows, sets `SCY_REG`, `DISPLAY_ON`).
     - Else: writes at most `prebuilt_row` (20 bytes), `clear_bridge_in_vram` (16 bytes if bridge destroyed), and `flush_hud_vblank()` (max 44 bytes if all 3 HUD flags fire simultaneously).

---

## 3. Critical Hardware & Logic Invariants (Do Not Break)

1. **BG Ring-Buffer Row Formula**:
   `wy_to_bg_row(block_wy, tr) = (13 - ((block_wy >> 3) + tr)) & 31` MUST stay coupled to:
   - `VIEWPORT_HEIGHT = 112` (`112 / 8 - 1 = 13`)
   - `SCY_REG = (uint8_t)(0U - (uint8_t)game.world_y)`
     If `VIEWPORT_HEIGHT` changes (e.g., to `120`), `13` must become `(VIEWPORT_HEIGHT / 8) - 1`.
2. **No Heavy Work or Blocking Calls After `wait_vbl_done()`**:
   Keep VBlank VRAM writes strictly bounded (currently max ~64 bytes worst-case, ~20 bytes typical). Never reintroduce 32-bit `%` or `/` in `main.c` or `game_logic.c`.
3. **`shadow_OAM` Ordering**:
   `render_sprites()` MUST run _before_ `wait_vbl_done()`, otherwise OAM DMA lags `SCY_REG` by 1 frame.
4. **C89 / SDCC Compatibility**:
   Keep variable declarations at block tops and avoid `inline` keywords in `.h` files so `lcc` compiles cleanly with default flags.
5. **Palette & Tile Index Coupling**:
   - `BG_TILE_VRAM_OFFSET = 0`, `BG_TILE_COUNT = 36`.
   - `HUD_TILE_VRAM_OFFSET = 36`, `HUD_TILE_COUNT = 30` (slots `36..65`).
   - (Current values: `BG_TILE_COUNT = 44`, HUD slots `44..75`, debug font `76..120` - see `README.md` 4.2.)
   - `HUD_GAUGE_DATA_OFFSET = (TILE_HUD_GAUGE_TOP - HUD_TILE_VRAM_OFFSET) * 16U`.
   - Fuel needle clears bits in both planes (`&= inv` -> color `0` white/yellow) over rows `4..7` of top tile and `0..5` of bottom tile. If user replaces `hud_tile_data` with a different palette scheme, update the needle bit-masking logic in `prepare_fuel_gauge_needle()` accordingly.
6. **Mirrored 16-px Sprites (`Ship`, `House`)**:
   `render_sprites()` swaps left and right tile IDs when `flip == 1` (`S_FLIPX`), in addition to setting `S_FLIPX` on both 8×8 halves. Preserve this when editing 2×1 or 2×2 sprite assets.
7. **Debug Code Stays Outside the Rules (Stage 9)**:
   Cheats, autopilot and the menu live in `src/debug/`. `game_logic.c` may only *read* `GameState.cheats` (via `CHEAT(g, flag)`, compiled to `0` when `CFG_DEBUG` is `0`) at points marked `DEBUG HOOK`, and call `pre_collision_hook`. With all cheats off the simulation must stay bit-identical (host tests `[1]`-`[10]`).

---

## 4. Known Issues / Remaining Technical Debt & Next Tasks

When the user continues this project in AntiGravity, these are the exact next items to address if requested:

### A. Integrating User's Prepared Tile Data

- The user stated they already have prepared Game Boy tile data (`"I already have tile data prepared for GB from earlier"`).
- Inspect user's tile format (GBTD `.c/.h`, `png2asset` `.c/.h`, or raw `.bin`), verify 2bpp color index mapping against DMG `0xE4` (`0=water/transparent`, `1=road/HUD bg`, `2=bank/mid`, `3=dark/outline`), and wire into `src/assets/{bg_tiles,hud_tiles,sprite_tiles}.{c,h}` and `river_map.c` (`PAT_TO_TILE` if bank tile indices change).

### B. 16-bit `world_y` Overflow Fix (High Priority for Marathon Play)

- Currently `world_y` and `slots[i].world_y_bot` are `uint16_t`. After `65,536` scanlines without dying (~9–18 min), `world_y` wraps to `0`, breaking `>=` bounds in `advance_scroll()` and collision checks.
- **Clean SM83-friendly fix (no 32-bit math needed)**:
  In `advance_scroll()`, whenever `g->world_y >= 0x8000U`, subtract `0x8000U` from `g->world_y`, all active `slots[i].world_y_bot`, and `g->destroyed_bridge_wy`. Because `0x8000` (`32,768`) is an exact multiple of `256` (`32 × 8` px BG map wrap) and `32` (block height), `SCY_REG`, `wy_to_bg_row()`, and `stream_wy` modulo `256` remain completely invariant.

### C. Missing Atari Features (Optional Parity Backlog)

1. **DMG Audio (`DoSound` port)**:
   - Implement Atari’s 2-channel audio on Game Boy APU (`NR10..NR14` sweep for missile fire + rising refuel pitch, `NR41..NR44` LFSR noise for jet engine scaled by `speed_y`, low-fuel beep when `fuel_hi < 0x40`, explosion decay).
2. **2-Player Alternating Mode**:
   - Port `SwapPlayers` by duplicating `{ level, random_lo_save, random_hi_save, lives, score_digits[6] }` for Player 1 and Player 2 and swapping on `MODE_EXPLODING` completion.
3. **Wide Bridge Explosion**:
   - Currently `clear_bridge_in_vram()` clears all 4 bridge tile columns immediately and spawns one `8×8` `OBJ_EXPLOSION1` at `obj_x = 63`. Upgrade `render_sprites()` to draw 2–3 `SPR_EXPLOSION1/2` sprites across `x = 64..95` during bridge detonation (Atari uses `TWO_COPIES` at `0xE0 | TWO_COPIES`, `XPos = 4`).
4. **Game Boy Color (`CGB`) Support**:
   - `RiverBlock.is_bright_green` already tracks Atari’s odd/even section green alternation (`1` on odd levels, `0` on even levels). Add `VBK_REG = 1` palette attribute writes per streamed row + `cpu_fast()` + `-Wm-yc` flag in `Makefile`.
5. **Atari Attract / Title Behavior & High-Score `!!!!!!` State**:
   - Atari caps score at `999,990` and triggers `MaxOut` (`!!!!!!` + Game Over); currently `add_score_tens()` clamps at `999,999` (`999990` if tens=0). Adjust if strict `MaxOut` Game Over is desired.

> Status (v0.13.0): A was replaced by the editable `art/` pipeline; B, C1-C5
> are implemented (v0.9.0 - v0.12.0). Open items: `docs/DEVLOG.md`.

---

## 5. Host-Side Verification Procedure (Without Emulator)

If you modify `river_gen.c`, `river_map.c`, `game_logic.c`, or `main.c`, always validate both with `lcc` (if `GBDK_HOME` is present) and a strict host C89 check using a mock `gb/gb.h`:

```bash
gcc -std=c89 -pedantic -Wall -Wextra -Werror \
  -Isrc -Itest \
  test/test_runner.c src/river_gen.c src/river_map.c src/game_logic.c \
  src/assets/bg_tiles.c src/assets/hud_tiles.c src/assets/sprite_tiles.c \
  -o test/test_runner && ./test/test_runner
```

(Today: `make test` - builds the runner, which `#include`s the sources, and syntax-checks `main.c`, `sound.c`, the assets of every theme, `src/debug/` and a `DEBUG=0` build.)

Expected baseline invariant from initial seed `(0x14, 0xA8)`:

- After `79` scroll-in frames (`0` input): `game_mode == 48`, `world_y == 158`, `lives == 3`, `level == 1`.
- First 5 spawned half-blocks of Section 1 (`level=1`):
  1. `sb=16 bp=2`: `HOUSE  x= 18 (2x, dir=0)`
  2. `sb=16 bp=1`: `SHIP   x= 71 (2x, dir=0)`
  3. `sb=15 bp=2`: `FUEL   x= 91 (1x, dir=0)`
  4. `sb=15 bp=1`: `HELI0  x= 66 (1x, dir=0)`
  5. `sb=14 bp=2`: `FUEL   x= 81 (1x, dir=0)`
- First winding section (`level=2`) begins at `sb=16 bp=2` with `prev=12 -> cur=8` (`HOUSE x=124`), and contains islands at `sb=11..10` and `sb=6..4`.

---

## 6. Stage 9 (v0.13.0) — Configuration File & Developer Tools

### 6.1 `src/config.h`

- Every tunable value is a `CFG_*` define with its default, unit and a description; `[ATARI]` marks original Atari 2600 values. Each define is wrapped in `#ifndef`, so the build can override it: `make CFG="-DCFG_START_LIVES=5"`; `make DEBUG=0` sets `CFG_DEBUG=0`.
- Included by `game_logic.h` (so by everything that uses `GameState`) and by `river_gen.c`.
- Mapping of the former literals: `CRISP_GB_CONTROLS` -> `CFG_CRISP_CONTROLS`; `76` jet start x; speeds `64/128/254/2`; missile `6`; fuel drain `0x20`, refuel `2` (clamp `>= 256 - step`); lives `3` / cap `9`; score tens `10/6/3/50/8`; seed `0x14/0xA8`; bridge flash `23`; `LOW_FUEL_LEVEL` `0x40` (`sound.c`).
- Speed checks were rewritten as `speed_y <= CFG_SPEED_MAX - CFG_SPEED_STEP` and `speed_y >= CFG_SPEED_MIN + CFG_SPEED_STEP`: identical to the old `<= 253` / `>= 65` for the even speeds that occur.

### 6.2 Cheat hooks in `game_logic.c` (the only debug code in the rules)

| Hook (`DEBUG HOOK` comment) | Cheat | Effect |
|---|---|---|
| fuel drain in `game_step_frame()` | `CHEAT_INF_FUEL` | no drain |
| fuel drain, `fuel_hi == 0` | `CHEAT_GOD` | no death, glides on an empty tank |
| jet vs. playfield in `check_collisions()` | `CHEAT_GOD` | ignored |
| jet vs. entity in `check_collisions()` | `CHEAT_GOD` | `destroy_entity()` (score, sound, bridge flash, `section_end++` for bridges) instead of death |
| enemy movement in `update_enemies()` | `CHEAT_FREEZE` | skipped (animations continue) |
| `update_missile()` | `CHEAT_RAPID_FIRE` | step `CFG_RAPID_MISSILE_SPEED` (12) instead of `CFG_MISSILE_SPEED` (6); hit windows (enemy height + 7 px) stay larger than the step |
| lives decrement on scroll-in, `finish_explosion()` | `CHEAT_INF_LIVES` | no decrement; `lives == 0` does not end the game |
| before `check_collisions()` | `pre_collision_hook` | bank guard + fuel top-up (`cheats.c`) |

`CHEAT(g, flag)` is `((g)->cheats & (flag))` with `CFG_DEBUG 1` and `0` otherwise; the hook call is inside `#if CFG_DEBUG`. New public helpers: `game_hits_playfield_row()` (was static `hits_playfield_row()`), `game_respawn()` (wraps `setup_section_spawn()`).

### 6.3 `src/debug/cheats.c` (hardware-independent)

- `cheats_input(g, joy)`: removes `J_SELECT` (menu key) and adds the autopilot's keys. The game logic still implements SELECT itself (tests `[7]`/`[8]`); in debug builds it simply never receives it.
- **Bank guard** (`guard_hook`): `jet_hits_banks(g, x)` tests every double-scanline of the jet (`world_y + 19 .. +31`, stricter than the 3 samples of `check_collisions()`). On a hit it searches `x ± 1 .. CFG_BANK_GUARD_RANGE`, centre side first (`x > 76` -> left first); at an island the centre side is blocked, so the jet keeps its channel.
- **Autopilot**: title / game over -> `START` when `frame_cnt & 0x20` (an edge every 64 frames); intro -> `A`; running -> target x = middle of the free span `CFG_AUTOPILOT_LOOKAHEAD` lines above the nose (`free_span()`: non-island `[4(4+w), 160-4(4+w))`, island: the side of `[16, 80-4w)` / `[80+4w, 144)` nearest to the jet). Low fuel: a depot inside that span. Without god mode, `autopilot_threat()` slows down (`J_DOWN`) for enemies / bridges within `CFG_AUTOPILOT_DODGE` lines and steers 10 px past enemies on the side with free water. Always holds `A` (the missile relaunches as soon as it is free).
- **Slow motion**: `cheats_step_due()` lets 1 of `1 << cheats_slowmo` frames through; `main.c` keeps rendering and keeps `prev_joy` of the last stepped frame (no lost presses).
- **Level warp**: `cheats_warp(g, level)` replays a fresh generator from the seed until `level` is reached; `save_section()` has then stored the random state of that section's first block in `random_*_save` (and the previous one in `save2`) exactly as in a real flight. Copies level + saves, sets `initial_spawn = 1` (no jet lost), `game_respawn()`. From the title / game over it calls `game_init()` first.
- Measured (test `[11]`): watch mode 60,000 frames from the title -> level 48, 0 deaths; autopilot + bank guard + infinite lives without god mode, 30,000 frames -> level 11.

### 6.4 `src/debug/debug_menu.c` (GBDK) and `main.c`

- Window map rows `4..17` are unused by the game; the menu draws there and sets `WY_REG = 0` while open (HUD rows `0..3` stay visible at the top). Closing restores `WY_REG = VIEWPORT_HEIGHT`. CGB attributes of rows `4..17` (`PAL_HUD_TEXT`) are written once at boot.
- Font: `debug_font.c`, 45 glyphs × 8 bytes (1 bpp), expanded at boot to 2 bpp tiles `76..120` (`plane0 = 0xFF`, `plane1 = glyph`: text colour 3 on colour 1). `#error` guards check the slot range.
- Menu writes use `set_win_tiles()` outside VBlank (GBDK waits for VRAM access per byte); only while paused, so the game's VBlank budget is untouched.
- `main.c`: `pad` / `prev_pad` (raw, menu edges) vs. `joy` / `prev_joy` (game, after `cheats_input()`). While the menu is open: `hide_all_sprites()` (shadow OAM `y = 0`), `bridge_flash = 0` (normal palette), `NR51 = 0` (mute), `vsync()`, perf timestamps reset (no lag frames counted), `prev_joy = pad & ~SELECT` (held keys are not new presses after closing).
- `make DEBUG=0` drops `src/debug/*.c` from `SRCS` and compiles all hooks away; CI builds the default `DEBUG=1`. `tools/profile_rom.py` never presses SELECT.

# Changelog

All notable changes to River Raid GB are recorded here.
Every code change, fixed problem and new feature must get an entry
(format based on [Keep a Changelog](https://keepachangelog.com/)).

## [0.9.0] - 2026-12-03

Baseline before this release: commit `13bd0c0` ("History", 2026-11-28), i.e. the
Stage 8 project described in `Technical.md`.

### Fixed
- **Jet exploded right after every take-off.** The starting road block was
  created with a collidable `OBJ_BRIDGE` entity directly under the parked jet, so
  the first `MODE_RUNNING` frame always registered a jet/bridge crash and nobody
  could get past the start. The starting road is still drawn with bridge tiles but
  now carries `OBJ_NONE`. Covered by host test `[4]` ("jet survives take-off").
- **Stutter during play (measured: 129 lag frames per 3,600 frames in DMG and CGB
  mode, all of them while flying).** Per-frame profiling showed a plain flying frame
  already cost ~112 of the 154 scanlines available, and frames that also built a BG
  row cost 170-222 scanlines. Fixes, all in the hot path:
  - `river_build_tile_row()` only computes the 1-3 edge columns per side and fills
    the rest with `TILE_FULL` / `TILE_EMPTY` (was a per-column loop with sub-tile
    math). Proven identical to the frozen Stage 8 builder for all 450 shapes x 4
    rows (host test `[3]`).
  - Sprites are written straight into `shadow_OAM` (`PUT_SPR` macro) instead of
    three GBDK calls (`set_sprite_tile` / `move_sprite` / `set_sprite_prop`) per
    sprite.
  - At most one heavy CPU job per frame: new-block bookkeeping, otherwise the next
    BG row, otherwise HUD tile preparation (`hud_pending`, flushed in a VBlank
    without a row stream).
  - CGB: the attribute row is cached per palette (`bg_row_pal[32]`) and only
    rewritten when the section palette of that BG row changes.
  - `check_collisions()` skips every block that neither the jet nor the missile
    overlaps (3-4 of 6 blocks per frame).
  - Result in CI (PyBoy, 3,600 frames scripted play): **0 lag frames** on DMG and
    CGB; worst flying frame 147 / 154 scanlines, typical flying frame ~96.
- **CI reported success although host tests failed.** `make test | tee` swallowed
  the exit code. The workflow now runs every step with `bash -eo pipefail`.
- **Fuel needle moved in 8 coarse jumps instead of 32 pixel steps.** The Stage 8
  instruction to change `fuel_hi >> 5` to `fuel_hi >> 3` in `src/game_logic.c` had
  never been applied, so `HUD_DIRTY_FUEL` only fired every 32 `fuel_hi` steps while
  `main.c` draws the needle with `fuel_hi >> 3`. Both the drain and the refuel paths
  now use `FUEL_NEEDLE_SHIFT` (3). Covered by host test `[4]`.
- **Small stutters / dropped frames ("takılma") caused by VBlank overruns.** HUD
  writes (score, needle tiles, lives) could land in the same VBlank as a 20-byte BG
  row stream and the bridge clear. GBDK then busy-waits on STAT for the bytes that
  no longer fit into VBlank, stealing CPU time from the next frame. `main.c` now does
  at most one VRAM job group per VBlank (BG row and/or bridge clear, otherwise HUD);
  HUD updates are deferred by one frame when the stream used the VBlank.
- **Frame loop used the deprecated `wait_vbl_done()`.** Replaced with `vsync()`
  as required by the GBDK-2020 4.2+ migration notes.
- **ISRs were installed without a critical section.** `add_VBL()` / `add_LCD()` and
  the STAT/LYC setup now run inside `CRITICAL { }` as the GBDK docs require.
- **16-bit `world_y` wrap after ~9-18 minutes without dying.** `advance_scroll()`
  now rebases all world coordinates by `0x8000` when `world_y` reaches `0xC000`
  (`rebase_world()`); `0x8000` is a multiple of 256 and 32 so `SCY` and the BG ring
  rows are unchanged. Covered by host test `[5]`.
- **Score overflow did not match the Atari.** `add_score_tens()` used to clamp to
  `999999`; it now implements Atari `MaxOut`: above 999,990 the score shows
  `!!!!!!`, lives are blanked and the game ends. Covered by host test `[6]`.
- **Code did not match the documented C89 rule.** `src/river_gen.c` and
  `src/game_logic.c` (still the C99 Stage 6/7 versions) declared variables in the
  middle of blocks and inside `for (...)`. Both files were rewritten in C89 style
  (declarations at block top). The generator rewrite is proven bit-identical to the
  frozen reference over 3,000,000 blocks with random crashes (host test `[1]`).

### Added
- **Sound** (`src/sound.c`): DMG APU effects driven by `GameState.sfx_events` -
  engine hum on CH4 whose pitch follows `speed_y`, missile "pew" (CH1 sweep),
  enemy / bridge / jet explosions (CH4 noise), refuel tone and low-fuel warning
  (CH2, `fuel_hi < 0x40`), bonus-life jingle. The Atari `DoSound` routine was never
  fully analysed, so these are Game Boy-native approximations of the same events.
- **2-player alternating mode** (Atari `SwapPlayers`): per-player `level`, section
  seeds (`Save`/`Save2`), lives, score and first-spawn flag in `PlayerState`; players
  swap after every explosion while both still have jets. HUD shows `P1`/`P2`.
- **Title state**: power-on scrolls in the first bridge and waits; `SELECT` toggles
  1P/2P (HUD shows `1P`/`2P`), `START` begins. `SELECT`/`START` also work on the game
  over screen. In flight `SELECT` still toggles guided/straight missiles.
- **Wide bridge explosion**: a destroyed bridge now shows two explosion sprites 16 px
  apart over the bridge, like the Atari `TWO_COPIES` explosion.
- **Game Boy Color support** (`-Wm-yc`, still runs on DMG): BG palettes alternate
  per section like the Atari bright/dark green banks (`RiverBlock.is_bright_green`
  written to the CGB attribute map for every streamed row), separate HUD palette,
  per-object sprite palettes, bridge flash on CGB via palette swap.
- **HUD tiles** `TILE_HUD_BANG` (`!`) and `TILE_HUD_LETTER_P` (`P`);
  `HUD_TILE_COUNT` 30 -> 32 (VRAM slots 36..67).
- **Frame-timing instrumentation** in `main.c`: `perf_frames`, `perf_lag_frames`,
  `perf_ly_max`, `perf_late_frames`, plus per-iteration `perf_cost` (scanlines from
  `vsync()` return to the next `vsync()` call), `perf_ctx` (which jobs ran:
  NEWBLK / ROWBUILD / ROWWRITE / HUDPREP / HUDFLUSH), `perf_mode` and `perf_spr`
  (WRAM globals, visible in the `.noi` file).
- **`tools/profile_rom.py`**: headless PyBoy profiler that plays the ROM in DMG and
  CGB mode and reports lag frames (= visible stutter), the latest finishing
  scanline, a cost table per game mode x job combination and the worst iterations,
  plus screenshots. Results are posted to the PR and the job summary.
- **Host test `[10]` autopilot**: a simple bot (stay centred, keep firing) must
  reach level 2 within 6,000 frames - an end-to-end gameplay check that would have
  caught the take-off bug.
- **Host test suite restored** (`make test`): `test/test_runner.c`, mock
  `test/gb/gb.h` + `test/gb/cgb.h`, frozen `test/reference/river_gen_ref.c` and
  `test/reference/river_map_ref.c` (Stage 8 generator and tile-row builder).
  Tests: reference equivalence, Technical.md golden values, tile rows vs reference, scroll-in
  baseline, fuel needle, world_y rebase, scoring/MaxOut, 1P/2P lives and swapping,
  title state, 400,000-frame random-input soak with invariants; plus strict C89
  syntax check of `main.c` and `sound.c`.
- **GitHub Actions** (`.github/workflows/build.yml`): host tests, GBDK-2020 4.6.0
  ROM build (download verified by SHA-256), PyBoy profile, web build with the
  binjgb WebAssembly emulator (pinned commit), artifacts, job summary, PR comment,
  publishing to the `gh-pages` branch (`main` at the root, PRs under `preview/pr-N/`).
- **Web player** (`web/index.html`, `web/play.html`): play the ROM in the browser
  with keyboard controls (binjgb), ROM download link.
- `.gitignore` for build outputs and OS files.

### Changed
- `README.md`: play-online links, new controls (title / 1P-2P / START), `make test`,
  CI and profiler sections, updated VBlank rules (one job per frame, `vsync()`),
  directory tree and resolved "Known Limitations".
- `Makefile`: adds `src/sound.c`, CGB-compatible header and cartridge title, header
  dependencies, `make test` target.
- `GameState` gained `attract`, `num_players`, `cur_player`, `maxed_out`,
  `players[2]`, `sfx_events`, `refueling`; `hud_dirty` bits are now named
  (`HUD_DIRTY_SCORE/FUEL/LIVES/PLAYER`).
- `game_logic.c` split into `update_jet_physics()`, `update_missile()`,
  `check_collisions()`, `finish_explosion()` (behaviour unchanged except the fixes
  above).

### Removed
- Dead Stage 6/7 files `src/river_tiles.h` and `src/sprites.h` (replaced by
  `src/assets/*` in Stage 8, no longer included anywhere).
- Committed build outputs `river_raid.gb`, `river_raid.map`, `river_raid.noi` (now
  produced by CI) and `.DS_Store`.

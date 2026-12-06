# River Raid — Game Boy Port (GBDK-2020)

A faithful Game Boy (`DMG`, Game Boy Color enhanced) port of Carol Shaw’s **River Raid** (Atari 2600, Activision, 1982) built with **GBDK-2020** in C89/SDCC-compatible C.

The primary goal of this project is **1:1 behavioral parity** with the original Atari 2600 level-generation algorithm, PRNG, section checkpointing, object spawning, physics, and gameplay rules—mapped cleanly onto Game Boy 8×8 background tiles, `SCY` ring-buffer scrolling, OAM sprites, and a hardware Window HUD.

**Current version:** see [`VERSION`](VERSION), [`CHANGELOG.md`](CHANGELOG.md) (every change, fix and feature) and [`docs/DEVLOG.md`](docs/DEVLOG.md) (the development story and open items).

**Play in the browser** (binjgb WebAssembly emulator, built by CI; the ROM is always downloaded fresh, never from the browser cache):
- Latest `main`: https://mesutschwarz.github.io/River2027/
- Any earlier build: "All versions" at the bottom of that page, or `https://mesutschwarz.github.io/River2027/?build=<build id or version>`
- Pull request previews: `https://mesutschwarz.github.io/River2027/preview/pr-<N>/`
- Graphics preview of a build: `.../ci/assets-original.png` (linked on the page)

**Download ROMs:** [GitHub releases](https://github.com/mesutschwarz/River2027/releases) - one release per version and one pre-release per pull request (newest build, build history in the notes). **Level maps:** [docs/levels](docs/levels/README.md) - every level as a PNG.

---

## Table of Contents

- [1. Project Overview & Controls](#1-project-overview--controls) (incl. [Debug Menu](#debug-menu-select), [Configuration](#configuration-srcconfigh))
- [2. Building & Running](#2-building--running) (incl. [Graphics Themes](#graphics-themes), [Host Tests](#host-tests), [Level Maps](#level-maps), [Versioning](#versioning), [Releases & Version Archive](#releases--version-archive), [CI & Web Player](#continuous-integration--web-player), [Profiler](#frame-timing-profiler))
- [3. How the Atari 2600 Version Works & How We Ported It](#3-how-the-atari-2600-version-works--how-we-ported-it)
- [4. Game Boy Hardware Mapping & Performance Architecture](#4-game-boy-hardware-mapping--performance-architecture)
- [5. Codebase Reference](#5-codebase-reference)
- [6. How to Customize & Extend the Game](#6-how-to-customize--extend-the-game)
- [7. Known Limitations & Technical Notes](#7-known-limitations--technical-notes)

---

## 1. Project Overview & Controls

### Features
- **Exact Atari 2600 PRNG & Levels**: Uses the original 16-bit LFSR (`0xA814` seed, 57,337-section period) and produces the exact sequence of river widths, islands, bridges, houses, fuel depots, ships, helicopters, and planes across levels 1–48 (`47 ↔ 48` loop).
- **Exact Section Checkpointing**: Replays the current section on death, including Atari’s bridge-boundary rollback (`LooseJet`) when a player crashes before destroying an approaching bridge.
- **Faithful Physics & Rules**: Fractional horizontal inertia, vertical speed (`64..254`) returning automatically to cruise (`128`), fuel drain/refuel rates, enemy patrol activation/bank-bouncing, bonus lives every 10,000 points, guided vs. straight missiles, and Atari `MaxOut` (`!!!!!!` above 999,990 points).
- **1 or 2 Players**: Alternating 2-player mode like Atari `SwapPlayers` (per-player level, checkpoint, lives and score).
- **Sound**: Engine hum, missile, explosions, refuel and low-fuel warning, bonus-life jingle (DMG APU).
- **Atari 2600-Style Graphics** (default `original` theme): Game Boy sprites drawn in the style of the Atari version with Atari-like colour bands (yellow jet, tan/green/navy helicopter, red-and-white FUEL depot with see-through letters, white house with black roof, olive bridge with brown posts, grey road with yellow centre line), Atari river blue and green banks. Runs on the original DMG in 4 shades of grey.
- **Alternative `cute` Graphics Theme**: shaded Game Boy-style artwork, kept in the repo for local builds (`make THEME=cute`); not built or released by CI since v0.14.0.
- **Locked 60 FPS**: lag frames are measured in CI (see [Frame-Timing Profiler](#frame-timing-profiler)).
- **Atari-Style Window HUD**: Centered 6-digit score, boxed `E | 1/2 | F` fuel gauge with a 32-step sliding needle, lives counter, player indicator, and copyright footer.
- **Editable Text Artwork**: All graphics and colours are text files in `art/`, converted to C by `tools/gen_assets.py`; no pixel data is hardcoded inside game logic.
- **Every build kept**: one GitHub release per version / pull request with a build history, and every single build playable in the web player's version list.
- **Developer tools**: all tunable values in [`src/config.h`](src/config.h), and a [debug menu on SELECT](#debug-menu-select) with god mode, bank guard, autopilot, infinite fuel / lives, freeze, rapid fire, slow motion, level warp and a one-switch **watch mode** (`make DEBUG=0` builds without it).
- **Level maps**: every level exported as a PNG by a separate tool ([Level Maps](#level-maps), browsable in [docs/levels](docs/levels/README.md)).

### Controls

| Input | Action |
|---|---|
| **D-Pad Left / Right** | Steer jet horizontally |
| **D-Pad Up / Down** | Accelerate (`254` max) / Decelerate (`64` min); neutral returns to cruise (`128`) |
| **A** or **B** | Fire missile (also launches the jet after the scroll-in) |
| **SELECT** | Opens the **[debug menu](#debug-menu-select)** (default build; 1P / 2P and missile mode are menu items there). Release build `make DEBUG=0`: title / game over: toggle **1P / 2P**; in flight: toggle **Guided Missile** (Novice, default ON) vs. **Straight Missile** (Expert) |
| **START** | Title / game over: start a new game |

Web player keyboard: arrows = D-Pad, **X** = A, **Z** = B, **Enter** = START, **Tab** = SELECT.

### Debug Menu (SELECT)

Press **SELECT** (web player: **Tab**) at any time. The game pauses, the
sound is muted, and the menu appears under the live HUD:

```text
 DEBUG V0.13.0
 LV02 SB16 LAG00000          level, section block, lag frames since power-on
>GOD MODE             OFF
 BANK GUARD           OFF
 AUTOPILOT            OFF
 INF FUEL             OFF
 INF LIVES            OFF
 FREEZE FOES          OFF
 RAPID FIRE           OFF
 SLOW MOTION          OFF
 WARP LEVEL         < 02 >
 MISSILE           GUIDED
 PLAYERS               1P
 WATCH MODE           OFF
```

**UP / DOWN** choose, **LEFT / RIGHT / A** change, **B / SELECT / START** close.

| Item | Effect |
|---|---|
| `GOD MODE` | The jet cannot die: enemies, fuel depots and bridges it touches explode and score as if shot; banks, islands and an empty tank are harmless. |
| `BANK GUARD` | Banks and islands push the jet back into the water (up to `CFG_BANK_GUARD_RANGE` px per frame; at island forks it stays in its channel). |
| `AUTOPILOT` | The jet flies itself: follows the middle of the river ahead, picks a channel at islands, steers to fuel when low, keeps firing, takes off and restarts games. Without god mode it also slows down and dodges enemies. A D-pad direction from you overrides its steering. |
| `INF FUEL` / `INF LIVES` | Tank stays full / respawns cost no jet. |
| `FREEZE FOES` | Ships, helicopters and planes stop moving. |
| `RAPID FIRE` | Missile flies twice as fast (`CFG_RAPID_MISSILE_SPEED`), i.e. twice the shots (one missile at a time, like the Atari). |
| `SLOW MOTION` | OFF / 1/2 / 1/4 game speed. |
| `WARP LEVEL` | LEFT / RIGHT choose level 1..48, **A** restarts at the start of that level (score and jets kept, costs no jet). |
| `MISSILE`, `PLAYERS` | Guided / straight missile; 1P / 2P (between games). |
| `WATCH MODE` | One switch for god mode + bank guard + autopilot + infinite fuel + infinite lives: open the menu, switch it on, close, and watch. |

How it is built: all debug code is in `src/debug/` (`cheats.c` = rules,
autopilot, warp - plain C, tested on the host by test `[11]`;
`debug_menu.c` = the GBDK screen; `debug_font.c` = 5x7 font). The game
rules in `game_logic.c` only read `GameState.cheats` at a few places marked
`DEBUG HOOK`. `make DEBUG=0` builds the game without any of it.
Cheats can also be on from power-on: `make CFG="-DCFG_DEBUG_BOOT_CHEATS=0x07"`
(bits `CHEAT_*` in `src/game_logic.h`).

### Configuration (`src/config.h`)

Every tunable value is a `CFG_*` define in [`src/config.h`](src/config.h)
with its default and a description; values marked `[ATARI]` are the
original Atari 2600 values. Edit the file, or override values for one build
without editing it: `make CFG="-DCFG_START_LIVES=5 -DCFG_FUEL_DRAIN=0x10"`.

| Group | Settings (default) |
|---|---|
| Developer tools | `CFG_DEBUG` (1, set by `make DEBUG=`), `CFG_DEBUG_BOOT_CHEATS` (0), `CFG_AUTOPILOT_LOOKAHEAD` (20), `CFG_AUTOPILOT_DODGE` (40), `CFG_AUTOPILOT_FUEL_SEEK` (0x90), `CFG_BANK_GUARD_RANGE` (12), `CFG_RAPID_MISSILE_SPEED` (12) |
| Controls | `CFG_CRISP_CONTROLS` (1 = crisp GB D-pad, 0 = Atari ramp-up), `CFG_GUIDED_MISSILE` (1) |
| Jet | `CFG_JET_START_X` (76), `CFG_SPEED_MIN` / `CRUISE` / `MAX` / `STEP` (64 / 128 / 254 / 2), `CFG_MISSILE_SPEED` (6) |
| Fuel | `CFG_FUEL_DRAIN` (0x20 per frame = 34 s per tank), `CFG_REFUEL_STEP` (2), `CFG_LOW_FUEL_WARNING` (0x40) |
| Lives & score | `CFG_START_LIVES` (3), `CFG_MAX_LIVES` (9), `CFG_SCORE_PLANE` / `HELI` / `SHIP` / `FUEL` / `BRIDGE` (10 / 6 / 3 / 8 / 50, in tens) |
| Level generator | `CFG_SEED_LO` / `CFG_SEED_HI` (0x14 / 0xA8) |
| Effects | `CFG_BRIDGE_FLASH_FRAMES` (23) |

The host tests check Atari behaviour with the defaults; a changed value can
make a test fail on purpose (e.g. another seed changes the golden levels).

---

## 2. Building & Running

### Prerequisites
- **GBDK-2020** 4.2 or newer (CI uses **4.6.0**).
- **Python 3** for `make assets` / `make check` (and Pillow for the graphics previews).
- Any accurate Game Boy emulator (**BGB**, **SameBoy**, **Emulicious**, or **mGBA**) or real DMG/GBC hardware via flashcart — or just the web player above.

### Build Commands

```bash
# Point GBDK_HOME to your GBDK-2020 installation (defaults to /opt/gbdk)
export GBDK_HOME=/path/to/gbdk

make clean
make                # river_raid.gb       (original Atari 2600-style graphics)
make THEME=cute     # river_raid_cute.gb  (alternative cute graphics, local builds only)
make DEBUG=0        # release build without the SELECT debug menu / cheats
make CFG="-DCFG_START_LIVES=5"   # override src/config.h values for one build
make assets         # after editing art/...: regenerate src/assets/...
make check          # version numbers consistent + generated assets up to date
make levels         # level maps -> docs/levels/level-NN.png (host cc, no GBDK)
```

This produces the ROM in the project root, along with `.map` and `.noi` debug files for BGB/Emulicious. Build outputs are not committed; CI builds them.

### Graphics Themes

| Theme | Command | ROM | Look |
|---|---|---|---|
| `original` (default) | `make` | `river_raid.gb` | Atari 2600-style sprites and colours |
| `cute` | `make THEME=cute` | `river_raid_cute.gb` | Shaded Game Boy-style redraw (v0.10.0); local builds only, not built / released by CI since v0.14.0 |

A theme is a directory `art/<theme>/` with `sprites.txt`, `background.txt` and `palettes.txt`; the HUD (`art/hud.txt`) is shared. Game logic, tile indices and timing are identical in every theme. See [4.5](#45-graphics--palettes) and [6.1](#61-changing-graphics).

### Host Tests

```bash
make test
```

Compiles `test/test_runner.c` with the host `gcc` (strict C89, `-Werror`) against the real `src/*.c` game logic and mock `test/gb/*.h` headers:

| # | Test |
|---|---|
| 1 | `river_gen.c` bit-identical to the frozen reference (`test/reference/`) over 3,000,000 blocks with random crashes |
| 2 | Golden values from `Technical.md` (first blocks, level 2 start, islands) |
| 3 | `river_build_tile_row()` identical to the frozen Stage 8 builder for all 450 shapes × 4 rows; road/bridge columns |
| 4 | Scroll-in baseline (`world_y` 158), take-off survives, 32-step fuel needle |
| 5 | `world_y` rebase keeps relative positions and BG ring rows |
| 6 | Scoring, bonus life, `MaxOut` |
| 7 | 1P lives / game over, 2P alternation |
| 8 | Title state (SELECT / START) |
| 9 | 400,000-frame random-input soak with invariants |
| 10 | Autopilot (stay centred, keep firing) reaches level 2 |
| 11 | Debug cheats (`src/debug/cheats.c`): watch mode 60,000 frames from the title (level 48, 0 deaths), guarded autopilot without god mode, warp = golden level 2 start and every level 1..48, infinite fuel / lives, god mode on an empty tank, freeze, rapid fire, slow motion, SELECT filter |

Plus a strict C89 syntax check of `main.c`, `sound.c` and the generated assets of every theme, of `src/debug/`, of a `DEBUG=0` build, and of the level map exporter (`tools/level_export/`).

### Level Maps

Every level as one PNG, browsable in the repository: **[docs/levels](docs/levels/README.md)**.

```bash
make levels                     # all 48 levels
make levels LEVELS=1            # one level (also LEVELS=1-5,12)
make levels SCALE=3 THEME=cute  # pixel scale, graphics theme
python3 tools/export_levels.py --levels 7 --dmg   # DMG grey shades
```

- `tools/level_export/level_export.c` is a host-only C89 program, independent of the ROM build. It `#include`s the game's own `src/river_gen.c`, `src/river_map.c` and the theme's generated `bg_tiles.c`, `sprite_tiles.c`, `theme.h`, so a map is exactly what the ROM generates; only the drawing of `main.c` (GBDK-only) is mirrored.
- `tools/export_levels.py` builds it with the host compiler (`--cc`, default `$CC` / `cc`), writes `docs/levels/level-NN.png` (standard-library `zlib`, no Pillow), `levels.json` (blocks, island blocks, ships, helicopters, planes, fuel, houses) and the index page `docs/levels/README.md`.
- CI: the **Level maps** workflow (`.github/workflows/levels.yml`) runs `make levels` for the levels listed in [`docs/levels/LEVELS`](docs/levels/LEVELS) and commits the result to `docs/levels/` on `main` (`[skip ci]`). It runs when that list, the exporter, the generator / tile mapper, `config.h` or the graphics change, or by hand (Actions → Level maps → Run workflow).
- Layout: **bottom = start** (the starting road / bridge, as after a respawn or the debug-menu level warp), **top = the bridge that ends the level**; 32 px per block, 160 px wide, scale 2 by default. Objects are drawn at their spawn position (ships, helicopters and planes move during play).

### Versioning

- Version format `MAJOR.MINOR.PATCH`; the single source of truth is the [`VERSION`](VERSION) file.
- `src/version.h` and the newest `## [x.y.z]` heading in `CHANGELOG.md` must match it — `make check` (`tools/check_version.py`) and CI fail otherwise.
- Every change set gets a new release section in `CHANGELOG.md` and bumps **MINOR** (features, graphics, behaviour) or **PATCH** (bug fixes only). The rules are at the top of `CHANGELOG.md`.
- Each CI run adds a **build number**: the web page shows `vX.Y.Z build N (<line>.build.N) - <commit>`, artifacts are named `river_raid-vX.Y.Z-buildN-<sha>`, and the ROM contains the text `RIVER RAID GB vX.Y.Z <theme>`.
- Every version also needs an entry in [`docs/DEVLOG.md`](docs/DEVLOG.md) (checked by `make check`).

### Releases & Version Archive

Every CI build is published by `tools/ci_publish.sh`.

GitHub releases: **one release per line**, updated by every build of that line, so the Releases tab stays tidy:

| Line | GitHub release tag | Type |
|---|---|---|
| builds of `main` with version X.Y.Z | `vX.Y.Z` | release (latest) |
| builds of pull request `P` | `pr-P` | pre-release |
| older versions from `tools/history.txt` | `vX.Y.Z` | release (back-fill, built once from its commit) |

Each build replaces the release assets and moves the tag to its commit. Assets: `river_raid-<tag>.gb` (original theme; releases up to v0.13.0 also have `river_raid_cute-<tag>.gb`), `river_raid-<tag>-debug-symbols.zip`, `river_raid-<tag>-web-player.zip`, graphics previews, `CHANGELOG.md`, `DEVLOG.md`, `BUILD-INFO.txt`. The release notes contain a **build history** table that is carried over from build to build (build id with play link, version, commit, date, DMG/CGB lag frames), the CI frame-timing table of the newest build and the version's CHANGELOG section.

**Every** build is archived on the `gh-pages` branch (`builds/<line>.build.<N>/` + `versions.json`) and listed under **All versions** at the bottom of the web player: one row per line with its newest build, "+ N earlier builds" to unfold the rest. Each ROM can be played (`index.html?build=<build id or line>`; `&theme=cute` for the cute ROM of builds up to v0.13.0) or downloaded. The player page also downloads the ROM itself and shows its version tag, size and SHA-256, so the build you are playing is always visible.

### Continuous Integration & Web Player

**Fast loop:** changes are committed straight to `main` with a new version and a CHANGELOG / DEVLOG entry. A few minutes later CI has released them (`vX.Y.Z`) and the web player at the site root plays the new ROM; any earlier version stays playable from "All versions". Pull requests remain possible for experiments (pre-release `pr-P`, preview under `preview/pr-P/`); `main` builds queue, PR builds cancel older runs of the same PR.

`.github/workflows/build.yml` runs on every push to `main` and every pull request:

1. `make check` (version consistency, generated assets up to date, DEVLOG entry).
2. `make test` (fails the build on any test failure).
3. Downloads GBDK-2020 4.6.0 (SHA-256 verified, cached), builds `river_raid.gb` (original theme) and checks its version/theme tag.
4. Profiles `river_raid.gb` with PyBoy (DMG + CGB) and reports lag frames and per-frame costs.
5. Checks the generated assets of every theme and renders the graphics preview (`ci/assets-original.png`).
6. Builds the web player: `web/` + the [binjgb](https://github.com/binji/binjgb) WebAssembly emulator (pinned commit, `simple.js` patched by `tools/site.py` to load `play.html?rom=...` without the browser cache) + the ROM + `CHANGELOG.txt` + `DEVLOG.txt`.
7. Uploads everything as an artifact.
8. `tools/ci_publish.sh`: updates the GitHub release of the line (see [Releases & Version Archive](#releases--version-archive)), back-fills older versions, and publishes to the `gh-pages` branch: `main` at the root, pull requests under `preview/pr-<N>/`, every build under `builds/<line>.build.<N>/` + `versions.json`.
9. Writes a job summary and comments on the PR (with the pre-release link).

`.github/workflows/levels.yml` (**Level maps**) renders the level maps into `docs/levels/` (see [Level Maps](#level-maps)).

**One-time setup:** *Settings → Pages → Build and deployment → Deploy from a branch → `gh-pages` / `(root)`*. (GitHub Pages for private repositories requires a paid plan.)

### Frame-Timing Profiler

`tools/profile_rom.py` (PyBoy, headless) plays the ROM for 3,600 frames in DMG and CGB mode and reads the `perf_*` globals of `main.c` via the `.noi` symbol file:

- **Lag frames** — main-loop iterations that missed a VBlank (= visible stutter).
- **Cost per iteration** — scanlines from `vsync()` return to the next `vsync()` call (budget 154), grouped by game mode and the job done in that frame (`NEWBLK`, `ROWBUILD`, `ROWWRITE`, `HUDPREP`, `HUDFLUSH`).

```bash
pip install pyboy
python tools/profile_rom.py river_raid.gb river_raid.noi ci-out --frames 3600
# optional: --max-lag 0 makes the script fail when any lag frame is detected
```

---

## 3. How the Atari 2600 Version Works & How We Ported It

The original Atari 2600 ROM (analyzed from Thomas Jentzsch’s annotated 6502 disassembly) interleaves game logic into a tight TIA scanline kernel because the 2600 has no framebuffer and only 128 bytes of RAM. To port it cleanly to Game Boy, we first separated the **logical state machines** from the **TIA hardware workarounds**.

### 3.1 Separating Game Logic from the TIA Display Kernel

In the original 6502 code:
- **Display-only code** (discarded): `MainLoop` TIA setup, `DisplayKernel` 2-line scanline loop, `VDELP1`, `HMOVE` strobe timing, `SetPosX` cycle-counting delays, `SetScorePtrs` (storing scores directly in sprite graphics pointers), and `DisplayState` 6-digit score trick.
- **Extracted game engine** (ported):
  - `NextRandom16` & `random` (two separate LFSRs)
  - `SaveSection`, `LooseJet`, `GameInit`, `InitTab`
  - `.setBlockVars` → `.contPage1` (riverbank and island generator)
  - `.skipRoad` → `.endNewShape` (object selection and placement)
  - `.loopEnemies` (enemy animation, patrol activation, bank-bouncing, plane wrapping)
  - `.checkCollisions`, fuel, jet inertia, missiles, and scoring.

### 3.2 The Two PRNGs

The Atari ROM uses **two independent LFSRs**—confusing them breaks level determinism:

1. **16-bit Level PRNG (`NextRandom16` → `random_lo`, `random_hi`)**
   - Seeded at `0x14, 0xA8` (`0xA814`).
   - Feedback tap: `tap = ((random_hi >> 7) ^ (random_hi >> 4)) & 1`.
   - Shifts `(random_hi << 8) | random_lo` left by 1 bit and inserts `tap` into bit 0 of `random_lo`.
   - Because this polynomial ($x^{16} + x^{13} + 1$) is not primitive over $GF(2)$, it does not traverse all 65,535 states—from `0xA814`, it has an exact cycle of **57,337 steps**.
   - **Important**: It is called **only** when generating a new half-block (twice per `section_block`), keeping level layouts 100% deterministic regardless of frame timing or enemy movement.

2. **8-bit Gameplay PRNG (`rng8`, Atari `random`)**
   - Updated once per frame (`tap = ((r << 3) ^ r) >> 7 & 1`, period **217** from seed `1`).
   - Used solely to randomly wake up stationary ships and helicopters (`moving = 1`) every 16th frame across active slots `0..4` (slots `0..2` have double chance).

### 3.3 Section Lifecycle & Two-Deep Checkpointing

Each **section** (stretch of river between bridges) has `16` logical blocks (`section_block` counts down `16 → 1`). Every logical block is split into `2` **half-blocks** (`block_part` counts down `2 → 1`), each `32` scanlines tall (`16` double-scanlines):
- **First half-block (`block_part` rolls `1 → 0`, reloads `2`)**: Decrements `section_block`, updates `pf_state`, and picks a new target width `pf1_pat_id`. Draws the **diagonal transition** from `prev_pat_id` to `cur_pat_id` and spawns 1 object.
- **Second half-block (`block_part` rolls `2 → 1`)**: Keeps `prev_pat_id == cur_pat_id` (straight walls), **unless** `section_block == 1`, where it activates the **Road & Bridge** (`is_road = 1`, `section_end = 0`, flips `is_bright_green` for the next section). Spawns a second object.

Because new blocks generate ahead of the player at the top of the screen (`slots[5]`), `section_block` rolls `1 → 0` and triggers `save_section()` **before** the player actually crosses the bridge. To avoid skipping ahead when dying *before* the bridge:
- `save_section()` backs up `random_lo_save/hi_save` into `random_lo_save2/hi_save2` before saving the new section start.
- On death, `river_gen_on_player_crash()` (Atari `LooseJet`) checks if the bottom (`slots[0]`) and top (`slots[5]`) of the screen belong to different sections (`bottom_bright != top_bright`). If the bridge was *not* hit/destroyed (`section_end == 0`) and the top block is already past the road (`!top_is_road`), it rolls `level` back by 1 and restores `Save2`. *(Even Atari’s `46 ↔ 48` edge-case wrap in `LooseJet` is preserved.)*

### 3.4 The 4-State Island Machine

- **Odd levels** (`level & 1 == 1`): Straight river (`pf1_pat_id = 7`), bright green banks, `pf_state = 0`.
- **Even levels** (`level & 1 == 0`): Winding river with dark green banks and a 4-state `pf_state` machine (`ISLAND_FLAG = 0x80`, `CHANGE_FLAG = 0x40`):

| `pf_state` | Phase | Next State Rule | `pf1_pat_id` |
|---|---|---|---|
| `0x00` | Normal banks | 25% chance (`(random_lo & 0x30) == 0`) → `0x40`; else stay `0x00` | Forced `0` on transition; else random |
| `0x40` | Pre-island wide water | Always → `0xC0` | Random |
| `0xC0` | Island active | 25% chance (`(random_lo & 0x30) == 0`) → `0x80`; else stay `0xC0` | Forced `0` on transition; else random |
| `0x80` | Post-island wide water | Always → `0x00` | Random |

At `section_block == 2` (right before the bridge), if `pf_state == 0xC0`, it forces `0xC0 → 0x80` (`pf1_pat_id = 0`) so any open island tapers smoothly to a point before the river narrows to `12` at `section_block == 1`.

In levels `1..4` (`level < 5`), `valley_width = 6` caps random `pf1_pat_id` to `2..8` (keeping rivers wide for beginners). From level `5` onward, `pf1_pat_id` ranges `2..14` (`2..13` on islands).

### 3.5 Eliminating Atari Playfield Tables (`river_row_width`)

On the Atari 2600, Carol Shaw encoded riverbank and island slopes across two 256-byte ROM pages (`$FC` and `$FD`) indexed by `BankPtrTab`, `PageFlagTab`, `GetPageFlag`, `LoadPFPattern`, and `diffPF` arithmetic, plus swapping `PF1`/`PF2` pointers when `ISLAND_FLAG` is set.

Testing all **450** possible `(prev_pat_id, cur_pat_id, is_island)` combinations against the original `$FC`/`$FD` byte tables proved that the entire ROM playfield lookup system reduces to a single 5-line function in `river_gen.c`:

```c
uint8_t river_row_width(uint8_t prev_id, uint8_t cur_id, uint8_t y) {
    if (cur_id == prev_id) return cur_id;
    if (cur_id > prev_id) {
        uint8_t v = (uint8_t)(prev_id + 1 + y);
        return (v < cur_id) ? v : cur_id;
    } else {
        uint8_t v = (uint8_t)(cur_id + 16 - y);
        return (v < prev_id) ? v : prev_id;
    }
}
```

- **Normal (`!is_island`)**: Each side bank occupies `4 + w` playfield columns (`(4 + w) * 4` pixels).
- **Island (`is_island`)**: Outer banks are fixed at `4` columns (`16` px), and the center island spans `2 * w` columns (`8 * w` px centered at `x = 80`).

### 3.6 Object Spawning & Inverting `CalcPosX`

On Atari 2600, X positions are not stored in pixels—`CalcPosX` converts a `0..159` pixel X coordinate into a coarse CPU wait loop (`YPos = (x + 1) / 15`) and a 4-bit TIA `HMP1` fine offset (`(((x + 1) % 15) ^ 7) << 4`).

By tracing every 6502 Carry flag in `.skipRoad .. .endNewShape` (including `SBC level` with `C=0`, `ADC #8` in `.newHouse` with `C=1`, `ADC #45` in straight placement with `C=1`, and two’s-complement `EOR #$FF; ADC #81 / #160` edge-mirroring), we recovered the clean **`0..159` left-edge pixel X coordinates** directly in `river_gen_next_block()` and verified 0 mismatches across 2,000 simulated blocks.

### 3.7 The Scroll-In Speed Discovery

The Atari disassembly comments `.setBlockVars` (`LDA #3-1; DEC blockNum; BMI`) as "max speed = 3 lines/frame". Tracing the actual 6502 loop reveals `blockNum` counts `2 → 1 → 0 → -1`, executing only **2 iterations per frame**:
- Max speed (`254`) = **2.0 scanlines/frame** (`120 px/sec`)
- Cruise speed (`128`) = **1.0 scanline/frame** (`60 px/sec`)
- Min speed (`64`) = **0.5 scanlines/frame** (`30 px/sec`)

During the `79` scroll-in frames (`game_mode` `127 → 48`), `79 × 2 = 158` scanlines scroll by—landing the starting road (`world_y = 160`) at `world_y = 158`, directly beneath the jet! The starting road is drawn with bridge tiles but carries no collidable bridge object, so the jet can take off from it.

---

## 4. Game Boy Hardware Mapping & Performance Architecture

### 4.1 Why Atari Geometry Maps 1:1 to 8×8 Tiles

| Dimension | Atari 2600 | Game Boy (`DMG`) | Mapping |
|---|---|---|---|
| **Width** | `160 px` (`40` PF cols × `4 px`) | `160 px` (`20` tiles × `8 px`) | **2 PF columns = 1 tile wide** (exact 1:1) |
| **Height / Half-Block** | `32` scanlines (`16` double-lines × `2`) | `4` tile rows × `8` scanlines | **4 double-lines = 1 tile tall** (exact 1:1) |
| **Viewport** | `160` scanlines | `112` scanlines (`14` tiles above Window) | `WY_REG = 112`, `WX_REG = 7` |
| **Status Bar** | `~39` scanlines below kernel | `32` scanlines (`20 × 4` Window tiles) | Hardware Window layer |

Checking all `450 × 4 = 1,800` possible tile rows revealed that **every riverbank and island edge in the entire game reduces to just 28 unique 8×8 tiles** (because bank edges step by at most ±1 PF column per double-scanline). Together with 4 road tiles and 12 bridge tiles (middle, left end and right end, 4 rows each) the entire playfield needs **44 BG tiles**.

### 4.2 Memory, VRAM & Tile Layout

- **Shared `$9000` BG/Window Tile Data**:
  - Slots `0..27`: 28 river/island tiles
  - Slots `28..31`: 4 road tiles (`tr = 0..3`)
  - Slots `32..35`: 4 bridge middle tiles (columns 9..10), `36..39` bridge left end (column 8), `40..43` bridge right end (column 11); all replaced with `BG_TILE_WATER` when the bridge is destroyed
  - Slots `44..75`: 32 HUD tiles (`hud_tiles.c`, including 2 dynamic VRAM slots `66..67` for the composited fuel needle, `!` for `MaxOut` and `P` for the player indicator)
  - Slots `76..120`: 45 debug menu font tiles (`src/debug/debug_font.c`, `CFG_DEBUG` builds only); slots `121..127` are free
- **Window map**: rows `0..3` = HUD (`WY_REG = 112`); rows `4..17` = debug menu, shown by moving the window to `WY_REG = 0` while the menu is open.
- **`$8000` Sprite Tile Data (`SPRITES_8x8`)**:
  - Slots `0..20`: 21 sprite tiles for Jet (`8×16`), Missile (`8×8`), Plane (`8×8`), Heli0/1 (`8×8`), Ship (`16×8`), Fuel (`8×24`), House + Tree (`16×16`), and Explosions (`8×8`).
- **BG Ring Buffer (`32 × 32` tilemap)**:
  - `SCY_REG = (uint8_t)(0U - (uint8_t)game.world_y)` scrolls smoothly upward.
  - World coordinates map to BG tilemap rows via `wy_to_bg_row(wy, tr) = (13 - ((wy >> 3) + tr)) & 31`.
- **Game Boy Color**: VRAM bank 1 holds the BG attribute map; each streamed row writes its palettes (section, or road + bridge, see [4.5](#45-graphics--palettes)), cached per BG row in `bg_row_pal[32]`.

### 4.3 Keeping a Locked 60 FPS (VBlank Budget & Ring Streaming)

Game Boy VBlank is only **10 scanlines (~1.09 ms / ~1,140 M-cycles)** and a whole frame is **154 scanlines**. Calling `set_bkg_tiles()` / `set_win_tiles()` outside VBlank forces GBDK to busy-wait for accessible VRAM, causing slowdown. This project stays locked at 60 FPS using these rules:

1. **Compute before `vsync()`**: Joypad polling, `game_step_frame()`, `river_build_tile_row()`, HUD buffer formatting, and `render_sprites()` (writing `shadow_OAM`) all execute during active scanlines, *before* `vsync()`.
2. **Synchronized OAM DMA**: Because `shadow_OAM` is updated before `vsync()`, GBDK’s VBlank ISR triggers OAM DMA at the start of VBlank in lockstep with `SCY_REG`. Sprites are written directly into `shadow_OAM` (`PUT_SPR`) instead of three GBDK calls per sprite.
3. **One VRAM job per VBlank**: either one BG row (20 bytes, plus 20 CGB attribute bytes when the palette changes) and/or the bridge clear, **or** the HUD update — never both. HUD updates wait (`hud_pending`) for a VBlank without a row stream.
4. **One heavy CPU job per frame**: new-block bookkeeping, otherwise building the next BG row, otherwise HUD tile preparation - and none in an iteration whose VBlank already wrote a BG row. A new 32-px block spawns 24 px above the viewport, so its 4 rows are streamed well before they become visible. Full-screen spawns use `DISPLAY_OFF` / `DISPLAY_ON`.
5. **Cheap hot paths**: `river_build_tile_row()` only computes the 1–3 edge columns per side; collisions only check blocks the jet or missile overlap; sprite attributes are constants; no 32-bit math or division (score is a 6-byte decimal array, `world_y` is rebased instead of widened).
6. **LCD STAT Sprite Clipping (`LYC = 112`)**: `lcd_hud_isr()` runs `HIDE_SPRITES` at scanline 112 so river sprites slide cleanly behind the Window HUD, and `vbl_restore_isr()` runs `SHOW_SPRITES` inside the VBlank interrupt. ISRs are installed inside `CRITICAL { }`.

The CI frame-timing table (PR comment / job summary / release notes) shows the current lag frames and per-frame costs; the build history of every release lists the lag frames of each build.

### 4.4 Window HUD & Composited Fuel Needle

The Window (`WY = 112`, `WX = 7`, `20 × 4` tiles) recreates the Atari 2600 status bar:
- **Row 0 (`cols 7..12`)**: 6-digit score (right-aligned, blank leading zeros; `!!!!!!` after `MaxOut`).
- **Rows 1–2 (`cols 7..11`)**: `5 × 2` boxed `E | 1/2 | F` fuel gauge converted from Atari `FuelTab0..4`. Whenever `fuel_hi >> 3` changes (32 steps across pixels `4..35`), `prepare_fuel_gauge_needle()` copies the matching base gauge column from `hud_tile_data[]`, clears a 1-pixel vertical needle (colour 0: white on DMG, yellow on CGB) across the interior scanlines, and uploads just those 2 dynamic tiles (`32` bytes) to `TILE_HUD_NEEDLE_TOP` / `TILE_HUD_NEEDLE_BOT`.
- **Row 3**: Remaining lives digit at `col 6`, the 6-tile copyright graphic at `cols 7..12`, and the player indicator (`1P`/`2P` on the title and game over screens, `P1`/`P2` in a 2-player game).

### 4.5 Graphics & Palettes

All tiles use the 4 Game Boy colour indices; on the DMG they map to the 4 grey shades (`BGP = OBP0 = 0xE4`), on the Game Boy Color every BG tile and every sprite picks one of 8 palettes. The palette **slots** are fixed (`src/assets/palettes.h`), the **colours** come from the theme (`art/<theme>/palettes.txt`).

The Atari 2600 draws each object in one colour **per scanline**. The `original` theme keeps that look by giving every object its own 3-colour sprite palette and mapping the Atari colour bands to palette colours (e.g. helicopter: tan rotor, dark green body, navy stripe). Transparent pixels show the river or bank, like the holes in the FUEL letters and house windows.

| BG palette | Used for | `original` colours 0 / 1 / 2 / 3 |
|---|---|---|
| 0 `PAL_BRIGHT`, 1 `PAL_DARK` | river, banks, islands, top row of the road block (alternate per section) | river blue / — / bank green / road edge grey |
| 2 `PAL_ROAD` | road block rows `tr` 0..2, columns 0..7 and 12..19 | yellow line / grey asphalt / — / dark grey edge |
| 3 `PAL_BRIDGE` | road block rows `tr` 0..2, columns 8..11 | river blue / olive / dark olive / brown |
| 4 `PAL_HUD` | window rows 1–2 (fuel gauge) | yellow needle / grey / — / black |
| 5 `PAL_HUD_TEXT` | window rows 0 and 3 (score, lives, logo) and the debug menu (rows 4..17) | — / grey / — / yellow |

| Sprite palette | Object (`original`: colours 1 / 2 / 3) |
|---|---|
| 0 `SPAL_JET` | player jet, missile, crash debris (blue / brown / yellow) |
| 1 `SPAL_ENEMY` | tanker (light blue / red-brown / black) |
| 2 `SPAL_FUEL` | fuel depot (— / white / red) |
| 3 `SPAL_HOUSE` | house (white / — / black) |
| 4 `SPAL_EXPLOSION` | explosions (— / light green / yellow) |
| 5 `SPAL_HELI` | helicopter (tan / dark green / navy) |
| 6 `SPAL_PLANE` | enemy jet (three blues) |
| 7 `SPAL_TREE` | tree (light green / — / olive) |

- `HOUSE_TILES` in `palettes.txt` sets the palette of each of the 4 house tiles: `original` = house on top, tree below; `cute` = house left, tree right.
- **Bridge hit**: the DMG inverts `BGP` for 23 frames; the CGB swaps palettes 0–3 with the theme's flash palettes.
- On the DMG every theme shows colour 0..3 as white / light grey / dark grey / black (river white, banks dark grey).

---

## 5. Codebase Reference

### 5.1 Directory Structure

```text
River2027/
├── VERSION                     # game version (single source of truth)
├── CHANGELOG.md                # versioning rules + every change per release
├── docs/DEVLOG.md              # development log: stages, decisions, measurements, open items
├── docs/levels/                # GENERATED level maps (make levels): level-NN.png, levels.json, README.md index
├── Makefile                    # make [THEME=...] [DEBUG=0] [CFG=...] / test / assets / check / levels / clean
├── Technical.md                # Development history and design notes (Stages 1-9)
├── .github/workflows/build.yml # CI: checks, tests, GBDK builds, profile, previews, releases, gh-pages
├── .github/workflows/levels.yml # CI: level maps -> docs/levels/ on main (list in docs/levels/LEVELS)
├── art/                        # EDIT GRAPHICS HERE (text pictures + colours)
│   ├── hud.txt                 # digits, fuel gauge, logo, ! and P (all themes)
│   ├── original/               # default theme: Atari 2600 look
│   │   ├── sprites.txt
│   │   ├── background.txt      # bank texture, road, bridge
│   │   └── palettes.txt        # CGB colours, house tile palettes
│   └── cute/                   # alternative theme (make THEME=cute, local builds only)
│       └── sprites.txt, background.txt, palettes.txt
├── src/
│   ├── config.h                # ALL TUNABLE VALUES (CFG_*) with defaults and descriptions
│   ├── main.c                  # GBDK init, ISRs, VRAM streaming, OAM, HUD, CGB attributes, perf counters
│   ├── version.h               # GAME_VERSION_* (must match VERSION)
│   ├── river_gen.h / .c        # Exact Atari 16-bit PRNG, island machine, spawning
│   ├── river_map.h / .c        # PAT_TO_TILE[256] + river_build_tile_row()
│   ├── game_logic.h / .c       # Physics, fuel, missiles, enemies, collisions, score, players
│   ├── sound.h / .c            # APU sound effects
│   ├── debug/                  # developer tools, left out by make DEBUG=0
│   │   ├── cheats.h / .c       # cheat flags, autopilot, bank guard, slow motion, level warp (host-tested)
│   │   ├── debug_menu.h / .c   # SELECT menu (GBDK window rows 4..17)
│   │   └── debug_font.h / .c   # 5x7 menu font (BG tiles 76..120)
│   └── assets/
│       ├── bg_tiles.h, sprite_tiles.h, hud_tiles.h   # tile indices (shared)
│       ├── palettes.h          # CGB palette slots (shared)
│       ├── hud_tiles.c         # GENERATED from art/hud.txt
│       ├── original/           # GENERATED: bg_tiles.c, sprite_tiles.c, theme.h
│       └── cute/               # GENERATED: bg_tiles.c, sprite_tiles.c, theme.h
├── test/
│   ├── test_runner.c           # Host test suite (make test)
│   ├── gb/gb.h, gb/cgb.h       # Minimal GBDK mocks for host builds
│   └── reference/              # Frozen Stage 8 generator and tile-row builder
├── tools/
│   ├── gen_assets.py           # art/ -> src/assets/, --check, --preview-dir, --theme
│   ├── export_levels.py        # make levels: level maps -> docs/levels/ (PNG + index)
│   ├── level_export/level_export.c  # host helper: game generator + graphics -> one level image
│   ├── check_version.py        # VERSION / version.h / CHANGELOG / DEVLOG consistency
│   ├── profile_rom.py          # PyBoy frame-timing profiler
│   ├── ci_publish.sh           # CI: one release per version / PR, back-fill, gh-pages + version archive
│   ├── site.py                 # CI: binjgb no-cache patch, release notes + build history, versions.json
│   └── history.txt             # older versions to release from their commits
└── web/                        # Web player: index.html (player + all versions), play.html (binjgb is added by CI)
```

---

### 5.2 `river_gen.h / .c` — Procedural Level Engine

Hardware-independent module with zero Game Boy dependencies.

- **`RiverObjType` enum**: `OBJ_NONE (0)`, `OBJ_EXPLOSION1..3 (1..3)`, `OBJ_PLANE (4)`, `OBJ_HELI0/1 (5..6)`, `OBJ_SHIP (7)`, `OBJ_BRIDGE (8)`, `OBJ_HOUSE (9)`, `OBJ_FUEL (10)`.
- **`RiverBlock` struct**:
  - `prev_pat_id`, `cur_pat_id` (`0..14`): Bank/island half-width IDs at bottom and top of the 32-line half-block.
  - `is_island`, `is_road`, `is_bright_green`: Block mode flags.
  - `obj_type`, `obj_x` (`0..159`), `obj_dir` (`0` = right, `1` = left), `obj_size` (`1`, `2`, or `4` × 8 px).
- **Key Functions**:
  - `river_gen_init_new_game(RiverGenState *s)`: Sets `level = 1`, seeds `CFG_SEED_LO, CFG_SEED_HI` (`0x14, 0xA8`), calls `river_gen_restart_section()`.
  - `river_gen_restart_section(RiverGenState *s)`: Restores PRNG from `random_lo_save/hi_save`, resets `section_block = 17`, `block_part = 1`, `pf1_pat_id = 12`, `pf_state = 0`.
  - `river_gen_on_player_crash(...)`: Implements Atari `LooseJet` section-boundary rollback using `Save2`.
  - `river_gen_next_block(RiverGenState *s, RiverBlock *out)`: Advances `block_part`/`section_block`, calls `next_random16()`, steps the 4-state island machine, picks `cur_pat_id`, and computes the spawned object + exact pixel X.
  - `river_row_width(prev_id, cur_id, y)`: Returns bank/island half-width `w` (`0..14`) at double-scanline `y` (`0..15`).

---

### 5.3 `river_map.h / .c` — Geometry-to-Tilemap Mapper

Translates logical `RiverBlock` descriptors into Game Boy tile indices.

- **`PAT_TO_TILE[256]`**: Maps the 8-bit 4-row `(left_4px, right_4px)` signature `(p3<<6)|(p2<<4)|(p1<<2)|p0` to one of the 28 river/island tile IDs (`0..27`).
- **`river_build_tile_row(const RiverBlock *b, uint8_t tr, uint8_t out_tiles[20])`**:
  - If `b->is_road`, emits `BG_TILE_ROAD_BASE + tr` on columns `0..7` and `12..19`, `BG_TILE_BRIDGE_L_BASE + tr` on column `8`, `BG_TILE_BRIDGE_BASE + tr` on columns `9..10` and `BG_TILE_BRIDGE_R_BASE + tr` on column `11`.
  - Otherwise computes the 4 double-scanline widths `w[0..3]` for `tr` (`0..3`), fills solid bank / open water columns directly, evaluates `PAT_TO_TILE` only for the 1–3 edge columns, and mirrors symmetrically onto `19 - tc`. Host test `[3]` proves the output identical to the original per-column builder.

---

### 5.4 `game_logic.h / .c` — Physics, Enemies, Collisions & Scoring

Maintains `GameState` (`slots[6]`, player/missile state, fuel, `score_digits[6]`, `hud_dirty`, `players[2]`, `sfx_events`).

- **`GameModeState`**:
  - `MODE_RUNNING (0)`: Active flight.
  - `MODE_INTRO_SCROLL (48)`: Paused after spawn scroll-in, waiting for player input (or SELECT/START on the title state).
  - `MODE_SCROLL_IN (127..49)`: Scrolls starting bridge into view at `speed_y = 254` (`79` frames).
  - `MODE_EXPLODING (223..128)`: `96`-frame death explosion before respawn / player swap / Game Over.
  - `MODE_GAME_OVER (255)`: Waits for `START` (`SELECT` toggles 1P/2P).
- **Key Functions**:
  - `game_boot(GameState *g)`: Power-on title state.
  - `game_init(GameState *g)`: Initializes a `CFG_START_LIVES`-life game for `num_players` players (`guided_missile = CFG_GUIDED_MISSILE`).
  - `game_step_frame(GameState *g, uint8_t joy, uint8_t prev_joy)`: Runs one 60 Hz tick:
    1. `update_enemies()`: Updates `rng8`, activates ship/heli movement, animates rotors/explosions, moves planes (`1 px/frame` wrapping `0..159`), and moves active ships/helis (`1 px / 2 frames` bouncing off banks via `game_hits_playfield_row()`).
    2. Handles mode state transitions (`GAME_OVER`, `INTRO_SCROLL`, `SCROLL_IN`, `EXPLODING` → `finish_explosion()`).
    3. Drains fuel (`-0x20` per frame; `2,048` frames ≈ 34.1 s full tank).
    4. `update_jet_physics()`: horizontal inertia (`CRISP_GB_CONTROLS`) and vertical `speed_y` (`64..254`, cruise `128`).
    5. `advance_scroll()`: Runs the 2-iteration `pos_y_lo` fractional accumulator, rebases `world_y` at `0xC000`, and spawns new blocks when `world_y + VIEWPORT_HEIGHT + 24 >= top_wy`.
    6. `update_missile()`: Moves or fires missile (`6 px/frame` upward).
    7. `check_collisions()`: Jet vs. Playfield (`dy0/dym/dy1`), Missile vs. Entities & Playfield, and Jet vs. Entities (refueling `+2` `fuel_hi`/frame on `OBJ_FUEL`, crashing on enemies/bridge), only for blocks the jet or missile overlap. Hits go through `destroy_entity()` (score, sound, bridge flash).
  - `game_respawn(GameState *g)`: restarts the current section (used by the debug level warp).
  - `game_hits_playfield_row(b, y, x0, x1)`: bank / island test of one double-scanline (also used by the debug autopilot and bank guard).
- **Debug hooks** (`CFG_DEBUG` builds): `GameState.cheats` (`CHEAT_GOD`, `CHEAT_INF_FUEL`, `CHEAT_INF_LIVES`, `CHEAT_FREEZE`, `CHEAT_RAPID_FIRE`) is read at the places marked `DEBUG HOOK`, and `GameState.pre_collision_hook` runs right before `check_collisions()`. Both are only set by `src/debug/cheats.c`; with `CFG_DEBUG 0` the checks compile to nothing.

---

### 5.5 `main.c` — GBDK Hardware Loop & Rendering

- **`wy_to_bg_row(block_wy, tr)`**: Maps world height to the 32-row BG ring buffer.
- **`block_palette(b, tr)`**: CGB palette of a tile row (section, or `PAL_ROAD` for road rows `tr` 0..2; `write_bkg_row()` then puts `PAL_BRIDGE` into columns 8..11).
- **`draw_all_slots_lcd_off()`**: Used on initial boot and respawn to safely write all 6 blocks (`24` rows) while `DISPLAY_OFF`.
- **`clear_bridge_in_vram(block_wy)`**: Replaces columns `8..11` (`4×4` tiles) with `BG_TILE_WATER` when the bridge is destroyed.
- **`prepare_fuel_gauge_needle()`**: Composites the 1-px fuel needle onto `needle_tile_top`/`needle_tile_bot` from `hud_tile_data`.
- **`render_sprites()`**: Writes Jet, Missile, visible block entities and the two-copy bridge explosion straight into `shadow_OAM` (`PUT_SPR`) using `+8/+16` hardware OAM offsets, `S_FLIPX` mirroring, left/right tile swapping for 16-px mirrored sprites (`Ship`, `House`) and per-object CGB sprite palettes (house tiles: `HOUSE_PAL_*` from `theme.h`). Clears only `[spr .. prev_spr_count - 1]`. (`tools/level_export/level_export.c` mirrors `block_palette()` and this function to draw the level maps; keep them in step.)
- **`lcd_hud_isr()` / `vbl_restore_isr()`**: `LYC = 112` hides sprites under the Window HUD; VBlank restores `SHOW_SPRITES`.
- **Debug menu (`CFG_DEBUG`)**: raw joypad `pad` / `prev_pad` goes to `debug_menu_update()`; while it is open the game is paused (`hide_all_sprites()`, no lag frames counted). Otherwise `cheats_input()` filters the joypad and `cheats_step_due()` decides whether `game_step_frame()` runs (slow motion).
- **`perf_*` globals**: frame/lag counters and per-iteration cost used by `tools/profile_rom.py`.
- **`game_version_tag[]`**: `"RIVER RAID GB vX.Y.Z <theme>"` stored in ROM (shown by the web player's ROM check).

---

### 5.6 `art/` and `src/assets/` — Tile Data & Palettes

- `art/` is the **source** of all graphics: text pictures using `.` `-` `o` `#` for colour 0..3 (legend in each file). A picture header `== NAME NAME ...` lists the 8×8 tiles it is cut into (left→right, top→bottom), so multi-tile objects (jet, ship, fuel, house, road block, bridge) are drawn in one piece. A tile name may repeat when the pixels are identical (the two middle bridge columns).
- `art/<theme>/palettes.txt` holds the CGB colours (`#rrggbb`) of every palette slot, the bridge-hit flash palettes and `HOUSE_TILES`.
- `tools/gen_assets.py` writes `src/assets/hud_tiles.c` and, per theme, `src/assets/<theme>/bg_tiles.c`, `sprite_tiles.c` and `theme.h` (do not edit those by hand). The 28 river/island tiles are computed from their bank patterns and stamped with `BANK_TEXTURE`.
- `src/assets/*.h` define tile counts, indices (`SPR_*`, `TILE_HUD_*`, `BG_TILE_*`) and palette slots (`PAL_*`, `SPAL_*`) shared by all themes.
- `python3 tools/gen_assets.py --preview-dir out` renders `out/assets-<theme>.png`: a mock game screen in DMG and CGB colours.

---

### 5.7 `sound.h / .c` — Sound Effects

`game_step_frame()` sets `GameState.sfx_events` bits; `main.c` calls `sound_update(&game)` once per frame:

| Channel | Use |
|---|---|
| CH1 | Missile "pew" (pitch sweep), bonus-life jingle |
| CH2 | Refuel tone, low-fuel warning (`fuel_hi < CFG_LOW_FUEL_WARNING`, 0x40) |
| CH4 | Engine hum (pitch follows `speed_y`), enemy / bridge / jet explosions |

The Atari `DoSound` routine was not fully analysed; these are Game Boy-native approximations of the same events.

---

## 6. How to Customize & Extend the Game

### 6.1 Changing Graphics

1. Edit the pictures in `art/<theme>/sprites.txt`, `art/<theme>/background.txt`, `art/hud.txt`, or the colours in `art/<theme>/palettes.txt` (keep the picture sizes and the `== NAME` headers).
2. Run `make assets` (or `python3 tools/gen_assets.py`) to regenerate `src/assets/`.
3. Optional: `python3 tools/gen_assets.py --preview-dir out` to check the result in DMG and CGB colours.
4. Build that theme (`make` or `make THEME=cute`).
5. Add a `CHANGELOG.md` entry and a `docs/DEVLOG.md` entry, bump `VERSION` / `src/version.h` if this starts a new release, then `make check`.

New theme: copy `art/original/` to `art/<name>/`, add `<name>` to `THEMES` in the `Makefile`, run `make assets`, build with `make THEME=<name>`.

Rules worth knowing:
- **Sprites**: colour 0 is transparent; objects are drawn facing right (the game mirrors them). Each object has one 3-colour palette (`SPAL_*`), the house picture has one per tile (`HOUSE_TILES`).
- **Road / bridge**: the top tile row of the road block uses the section palette, rows 0..2 the road palette (columns 0..7, 12..19) and the bridge palette (columns 8..11) — see [4.5](#45-graphics--palettes). Colour 0 of the bridge palette must be the river colour (a shot bridge becomes water tiles).
- **HUD**: keep the fuel gauge interior on rows 4..7 of the top and 0..5 of the bottom gauge tiles (the needle is drawn there by `prepare_fuel_gauge_needle()`).
- **New tiles / bigger sprites**: add the index in the matching `src/assets/*.h`, draw it in every theme, and use it in `main.c` (`render_sprites()` / HUD code). BG slots `121..127` are still free (`76..120` hold the debug font).

### 6.2 Tuning Controls & Gameplay Constants

All of these are in [`src/config.h`](src/config.h) (see [Configuration](#configuration-srcconfigh)); no game code has to be edited:
- **Atari vs. Crisp Controls**: `CFG_CRISP_CONTROLS 0` restores Atari’s exact `dx_speed += 8` ramp-up, `1` (default) gives instant GB D-pad responsiveness.
- **Default Missile Mode**: `CFG_GUIDED_MISSILE 0` for straight shots by default.
- **Fuel Burn & Refuel Speed**: `CFG_FUEL_DRAIN` (`0x20` per frame, ~34 s full tank; `0x30` for harder fuel management), `CFG_REFUEL_STEP` (`2` per frame over a depot).
- **Scoring & Lives**: `CFG_SCORE_*` (units of 10 points), `CFG_START_LIVES`, `CFG_MAX_LIVES`. The bonus life every 10,000 points is the Atari rule in `add_score_tens()`.
- **Speeds**: `CFG_SPEED_MIN` / `CRUISE` / `MAX` / `STEP`, `CFG_MISSILE_SPEED`.
- **Jet Position / Viewport** (`src/game_logic.h`):
  - `VIEWPORT_HEIGHT` (`112`) and `JET_SCREEN_Y` (`92`) can be adjusted together (keep `VIEWPORT_HEIGHT` a multiple of 8 matching `WY_REG` and `LYC_REG`).

After any change run `make test`; CI also re-profiles the ROM and shows whether a change introduced lag frames.

### 6.3 Changing PRNG Seeds or Difficulty Curves

- **Starting Seed** (`src/config.h`):
  - Change `CFG_SEED_LO` / `CFG_SEED_HI` (`0x14` / `0xA8`, must not both be `0x00`) to generate completely different river campaigns! (Host tests `[1]`, `[2]`, `[10]` and `[11]` assume the original seed.) The level maps in `docs/levels/` follow automatically (the Level maps workflow runs on `config.h` changes).
- **Enemy Mix & Straight/Winding Alternation** (`src/river_gen.c`):
  - `ENEMY_ID_TAB[8]` controls enemy ratios; `s->level >= 3` gates when planes appear; `s->level < 5` enables `valley_width = 6`; `s->level & 1` controls straight vs. winding sections.

### 6.4 Sound, Game Boy Color Palettes and 2-Player Mode

All three are implemented (see [5.7](#57-soundh--c--sound-effects), [4.5](#45-graphics--palettes) and [5.4](#54-game_logich--c--physics-enemies-collisions--scoring)):
- **Sound**: tweak the register values per effect in `src/sound.c`.
- **CGB palettes**: edit `art/<theme>/palettes.txt` and run `make assets`; the graphics preview picks them up automatically.
- **2 players**: `PlayerState players[2]` holds `{ level, Save, Save2, lives, score_digits[6], initial_spawn, out }`; the swap happens in `finish_explosion()`.

---

## 7. Known Limitations & Technical Notes

1. **Sound is an approximation** of the Atari effects, not a register-level port of `DoSound`.
2. **Profiler coverage**: the PyBoy script plays with simple scripted input and dies often, so frames from later levels (more planes, more sprites) are less covered; check the CI frame-timing table after heavier changes.
3. **Atari colours on the Game Boy**: an Atari object can change colour on every scanline; a Game Boy sprite has 3 colours, so the `original` theme uses at most 3 colours per object (the bridge's yellow middle plank is drawn olive; the jet crash debris uses 3 of its colours). Some objects are 1–2 lines shorter to fit 8×8 tiles (helicopter, tree). The DMG shows everything in 4 greys.
4. **Browser caching**: GitHub Pages cannot send custom HTTP headers. The ROM, `versions.json` and the player scripts are always fetched with unique URLs / `no-store`; the `index.html` page itself may be served from cache for a few minutes after a deploy, but the ROM check on the page always shows the ROM that is really playing.
5. **Release tags move**: `vX.Y.Z` and `pr-P` always point at the newest build of their line (the release is recreated by every build). To get an exact earlier build use the web player's version archive (`?build=<line>.build.<N>`) or the commit listed in the build history.
6. **Resolved in 0.9.0**: 16-bit `world_y` wrap (now rebased), single bridge explosion sprite (now Atari-style two copies), 1-player only (now 1P/2P). See `CHANGELOG.md` and `docs/DEVLOG.md`.
7. **Debug build is the default** (v0.13.0): SELECT opens the debug menu. Build with `make DEBUG=0` for the plain game with the Atari SELECT functions.
8. **`cute` theme is local only** (v0.14.0): its sources (`art/cute/`, `src/assets/cute/`) are kept, checked by `make check` / `make test` and build with `make THEME=cute`, but CI no longer builds, releases or publishes it. Archived builds up to v0.13.0 keep their cute ROMs in "All versions".
9. **Level maps show spawn positions** (v0.15.0): `tools/level_export/level_export.c` mirrors the drawing code of `main.c`; when `render_sprites()` or `block_palette()` change, update it too. Moving enemies are drawn where they appear, not where they are when the jet arrives.

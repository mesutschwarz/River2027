# River Raid — Game Boy Port (GBDK-2020)

A faithful Game Boy (`DMG`) port of Carol Shaw’s **River Raid** (Atari 2600, Activision, 1982) built with **GBDK-2020** in C89/SDCC-compatible C.

The primary goal of this project is **1:1 behavioral parity** with the original Atari 2600 level-generation algorithm, PRNG, section checkpointing, object spawning, physics, and gameplay rules—mapped cleanly onto Game Boy 8×8 background tiles, `SCY` ring-buffer scrolling, OAM sprites, and a hardware Window HUD.

---

## Table of Contents

- [River Raid — Game Boy Port (GBDK-2020)](#river-raid--game-boy-port-gbdk-2020)
  - [Table of Contents](#table-of-contents)
  - [1. Project Overview \& Controls](#1-project-overview--controls)
    - [Features](#features)
    - [Controls](#controls)
  - [2. Building \& Running](#2-building--running)
    - [Prerequisites](#prerequisites)
    - [Build Commands](#build-commands)
  - [3. How the Atari 2600 Version Works \& How We Ported It](#3-how-the-atari-2600-version-works--how-we-ported-it)
    - [3.1 Separating Game Logic from the TIA Display Kernel](#31-separating-game-logic-from-the-tia-display-kernel)
    - [3.2 The Two PRNGs](#32-the-two-prngs)
    - [3.3 Section Lifecycle \& Two-Deep Checkpointing](#33-section-lifecycle--two-deep-checkpointing)
    - [3.4 The 4-State Island Machine](#34-the-4-state-island-machine)
    - [3.5 Eliminating Atari Playfield Tables (`river_row_width`)](#35-eliminating-atari-playfield-tables-river_row_width)
    - [3.6 Object Spawning \& Inverting `CalcPosX`](#36-object-spawning--inverting-calcposx)
    - [3.7 The Scroll-In Speed Discovery](#37-the-scroll-in-speed-discovery)
  - [4. Game Boy Hardware Mapping \& Performance Architecture](#4-game-boy-hardware-mapping--performance-architecture)
    - [4.1 Why Atari Geometry Maps 1:1 to 8×8 Tiles](#41-why-atari-geometry-maps-11-to-88-tiles)
    - [4.2 Memory, VRAM \& Tile Layout](#42-memory-vram--tile-layout)
    - [4.3 Keeping a Locked 60 FPS (VBlank Budget \& Ring Streaming)](#43-keeping-a-locked-60-fps-vblank-budget--ring-streaming)
    - [4.4 Window HUD \& Composited Fuel Needle](#44-window-hud--composited-fuel-needle)
  - [5. Codebase Reference](#5-codebase-reference)
    - [5.1 Directory Structure](#51-directory-structure)
    - [5.2 `river_gen.h / .c` — Procedural Level Engine](#52-river_genh--c--procedural-level-engine)
    - [5.3 `river_map.h / .c` — Geometry-to-Tilemap Mapper](#53-river_maph--c--geometry-to-tilemap-mapper)
    - [5.4 `game_logic.h / .c` — Physics, Enemies, Collisions \& Scoring](#54-game_logich--c--physics-enemies-collisions--scoring)
    - [5.5 `main.c` — GBDK Hardware Loop \& Rendering](#55-mainc--gbdk-hardware-loop--rendering)
    - [5.6 `src/assets/*` — Editable 2bpp Tile Data](#56-srcassets--editable-2bpp-tile-data)
  - [6. How to Customize \& Extend the Game](#6-how-to-customize--extend-the-game)
    - [6.1 Replacing Graphics (GBTD / `png2asset`)](#61-replacing-graphics-gbtd--png2asset)
    - [6.2 Tuning Controls \& Gameplay Constants](#62-tuning-controls--gameplay-constants)
    - [6.3 Changing PRNG Seeds or Difficulty Curves](#63-changing-prng-seeds-or-difficulty-curves)
    - [6.4 Adding Sound, Game Boy Color Palettes, or 2-Player Mode](#64-adding-sound-game-boy-color-palettes-or-2-player-mode)
  - [7. Known Limitations \& Technical Notes](#7-known-limitations--technical-notes)

---

## 1. Project Overview & Controls

### Features
- **Exact Atari 2600 PRNG & Levels**: Uses the original 16-bit LFSR (`0xA814` seed, 57,337-section period) and produces the exact sequence of river widths, islands, bridges, houses, fuel depots, ships, helicopters, and planes across levels 1–48 (`47 ↔ 48` loop).
- **Exact Section Checkpointing**: Replays the current section on death, including Atari’s bridge-boundary rollback (`LooseJet`) when a player crashes before destroying an approaching bridge.
- **Faithful Physics & Rules**: Fractional horizontal inertia, vertical speed (`64..254`) returning automatically to cruise (`128`), fuel drain/refuel rates, enemy patrol activation/bank-bouncing, bonus lives every 10,000 points, and guided vs. straight missiles.
- **Atari-Style Window HUD**: Centered 6-digit score, boxed `E | 1/2 | F` fuel gauge with a 32-step sliding needle, lives counter, and copyright footer.
- **Editable Asset Separation**: All 2bpp graphics live in standalone `src/assets/*_tiles.c/.h` files with zero pixel data hardcoded inside game logic.

### Controls

| Input | Action |
|---|---|
| **D-Pad Left / Right** | Steer jet horizontally |
| **D-Pad Up / Down** | Accelerate (`254` max) / Decelerate (`64` min); neutral returns to cruise (`128`) |
| **A** or **B** | Fire missile (also launches jet from `MODE_INTRO_SCROLL`) |
| **SELECT** | Toggle **Guided Missile** (Novice, default ON) vs. **Straight Missile** (Expert) |
| **START** | Restart new game when on `MODE_GAME_OVER` |

---

## 2. Building & Running

### Prerequisites
- **GBDK-2020** (tested with standard `lcc` / SDCC C89-compatible syntax).
- Any accurate Game Boy emulator (**BGB**, **SameBoy**, **Emulicious**, or **mGBA**) or real DMG/GBC hardware via flashcart.

### Build Commands

```bash
# Point GBDK_HOME to your GBDK-2020 installation (defaults to /opt/gbdk)
export GBDK_HOME=/path/to/gbdk

make clean
make
```

This produces `river_raid.gb` in the project root, along with `.map`, `.sym`, and `.noi` debug files for BGB/Emulicious.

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

During the `79` scroll-in frames (`game_mode` `127 → 48`), `79 × 2 = 158` scanlines scroll by—landing the starting road (`world_y = 160`) at `world_y = 158`, directly beneath the jet!

---

## 4. Game Boy Hardware Mapping & Performance Architecture

### 4.1 Why Atari Geometry Maps 1:1 to 8×8 Tiles

| Dimension | Atari 2600 | Game Boy (`DMG`) | Mapping |
|---|---|---|---|
| **Width** | `160 px` (`40` PF cols × `4 px`) | `160 px` (`20` tiles × `8 px`) | **2 PF columns = 1 tile wide** (exact 1:1) |
| **Height / Half-Block** | `32` scanlines (`16` double-lines × `2`) | `4` tile rows × `8` scanlines | **4 double-lines = 1 tile tall** (exact 1:1) |
| **Viewport** | `160` scanlines | `112` scanlines (`14` tiles above Window) | `WY_REG = 112`, `WX_REG = 7` |
| **Status Bar** | `~39` scanlines below kernel | `32` scanlines (`20 × 4` Window tiles) | Hardware Window layer |

Checking all `450 × 4 = 1,800` possible tile rows revealed that **every riverbank and island edge in the entire game reduces to just 28 unique 8×8 tiles** (because bank edges step by at most ±1 PF column per double-scanline). Combined with 4 road tiles and 4 bridge tiles, the entire playfield needs only **36 BG tiles**.

### 4.2 Memory, VRAM & Tile Layout

- **Shared `$9000` BG/Window Tile Data**:
  - Slots `0..27`: 28 river/island tiles (`bg_tiles.c`)
  - Slots `28..31`: 4 road tiles (`tr = 0..3`)
  - Slots `32..35`: 4 bridge tiles (`tr = 0..3`, replaced with `BG_TILE_WATER` when destroyed)
  - Slots `36..65`: 30 HUD tiles (`hud_tiles.c`, including 2 dynamic VRAM slots `58..59` for the composited fuel needle)
- **`$8000` Sprite Tile Data (`SPRITES_8x8`)**:
  - Slots `0..20`: 21 sprite tiles (`sprite_tiles.c`) for Jet (`8×16`), Missile (`8×8`), Plane (`8×8`), Heli0/1 (`8×8`), Ship (`16×8`), Fuel (`8×24`), House (`16×16`), and Explosions (`8×8`).
- **BG Ring Buffer (`32 × 32` tilemap)**:
  - `SCY_REG = (uint8_t)(0U - (uint8_t)game.world_y)` scrolls smoothly upward.
  - World coordinates map to BG tilemap rows via `wy_to_bg_row(wy, tr) = (13 - ((wy >> 3) + tr)) & 31`.

### 4.3 Keeping a Locked 60 FPS (VBlank Budget & Ring Streaming)

Game Boy VBlank is only **10 scanlines (~1.09 ms / ~1,140 M-cycles)**. Calling `set_bkg_tiles()` / `set_win_tiles()` outside VBlank forces GBDK to busy-wait on HBlank for every byte, causing severe slowdown and flicker. This project stays locked at 60 FPS using five rules:

1. **Active-Frame Computation Before `wait_vbl_done()`**: Joypad polling, `game_step_frame()`, `river_build_tile_row()`, HUD buffer formatting, and `render_sprites()` (updating `shadow_OAM`) all execute during active scanlines `0..143`, *before* `wait_vbl_done()`.
2. **Synchronized OAM DMA**: Because `shadow_OAM` is updated before `wait_vbl_done()`, GBDK’s VBlank ISR triggers OAM DMA at the start of VBlank in lockstep with `SCY_REG`.
3. **1-Row-Per-Frame BG Streaming**: When a new 32-px block spawns (24 px above the viewport), `main.c` pre-builds **1 tile row (`20` bytes)** per frame across 4 frames—well before the block enters the screen, capping normal VBlank BG writes to 20 bytes. Full-screen spawns (`setup_section_spawn`) use `DISPLAY_OFF` / `DISPLAY_ON`.
4. **Zero 32-bit Division**: The SM83 CPU has no hardware multiply/divide. Score is stored as a 6-byte decimal array (`score_digits[6]`) updated via `add_score_tens()`, and HUD updates are gated by `hud_dirty` bits so VBlank never touches unchanged Window tiles.
5. **LCD STAT Sprite Clipping (`LYC = 112`)**: `lcd_hud_isr()` runs `HIDE_SPRITES` at scanline 112 so river sprites slide cleanly behind the Window HUD, and `vbl_restore_isr()` runs `SHOW_SPRITES` inside the hardware VBlank interrupt.

### 4.4 Window HUD & Composited Fuel Needle

The Window (`WY = 112`, `WX = 7`, `20 × 4` tiles) recreates the Atari 2600 status bar:
- **Row 0 (`cols 7..12`)**: 6-digit score (right-aligned, blank leading zeros).
- **Rows 1–2 (`cols 7..11`)**: `5 × 2` boxed `E | 1/2 | F` fuel gauge converted from Atari `FuelTab0..4`. Whenever `fuel_hi >> 3` changes (32 steps across pixels `4..35`), `prepare_fuel_gauge_needle()` copies the matching base gauge column from `hud_tile_data[]`, clears a 1-pixel vertical needle (`color 0` white/yellow) across the interior scanlines, and uploads just those 2 dynamic tiles (`32` bytes) to `TILE_HUD_NEEDLE_TOP` / `TILE_HUD_NEEDLE_BOT`.
- **Row 3**: Remaining lives digit at `col 6` and the 6-tile copyright graphic at `cols 7..12`.

---

## 5. Codebase Reference

### 5.1 Directory Structure

```text
river_raid_gb/
├── Makefile
└── src/
    ├── main.c                  # GBDK init, VBlank/LCD ISRs, VRAM streaming, OAM & HUD
    ├── river_gen.h / .c        # Exact Atari 16-bit PRNG, island machine, spawning
    ├── river_map.h / .c        # PAT_TO_TILE[256] + river_build_tile_row()
    ├── game_logic.h / .c       # Physics, fuel, missiles, enemy patrol, collisions, score
    └── assets/
        ├── bg_tiles.h / .c     # Editable 2bpp BG tiles (river, slopes, road, bridge)
        ├── hud_tiles.h / .c    # Editable 2bpp HUD tiles (digits, E/1/2/F gauge, copyright)
        └── sprite_tiles.h / .c # Editable 2bpp OAM sprite tiles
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
  - `river_gen_init_new_game(RiverGenState *s)`: Sets `level = 1`, seeds `0x14, 0xA8`, calls `river_gen_restart_section()`.
  - `river_gen_restart_section(RiverGenState *s)`: Restores PRNG from `random_lo_save/hi_save`, resets `section_block = 17`, `block_part = 1`, `pf1_pat_id = 12`, `pf_state = 0`.
  - `river_gen_on_player_crash(...)`: Implements Atari `LooseJet` section-boundary rollback using `Save2`.
  - `river_gen_next_block(RiverGenState *s, RiverBlock *out)`: Advances `block_part`/`section_block`, calls `next_random16()`, steps the 4-state island machine, picks `cur_pat_id`, and computes the spawned object + exact pixel X.
  - `river_row_width(prev_id, cur_id, y)`: Returns bank/island half-width `w` (`0..14`) at double-scanline `y` (`0..15`).

---

### 5.3 `river_map.h / .c` — Geometry-to-Tilemap Mapper

Translates logical `RiverBlock` descriptors into Game Boy tile indices.

- **`PAT_TO_TILE[256]`**: Maps the 8-bit 4-row `(left_4px, right_4px)` signature `(p3<<6)|(p2<<4)|(p1<<2)|p0` to one of the 28 river/island tile IDs (`0..27`).
- **`river_build_tile_row(const RiverBlock *b, uint8_t tr, uint8_t out_tiles[20])`**:
  - If `b->is_road`, emits `BG_TILE_ROAD_BASE + tr` on columns `0..7` and `12..19`, and `BG_TILE_BRIDGE_BASE + tr` on columns `8..11`.
  - Otherwise computes the 4 double-scanline widths `w[0..3]` for `tr` (`0..3`), evaluates columns `tc = 0..9`, and mirrors symmetrically onto `19 - tc`.

---

### 5.4 `game_logic.h / .c` — Physics, Enemies, Collisions & Scoring

Maintains `GameState` (`slots[6]`, player/missile state, fuel, `score_digits[6]`, `hud_dirty`).

- **`GameModeState`**:
  - `MODE_RUNNING (0)`: Active flight.
  - `MODE_INTRO_SCROLL (48)`: Paused after spawn scroll-in, waiting for player input.
  - `MODE_SCROLL_IN (127..49)`: Scrolls starting bridge into view at `speed_y = 254` (`79` frames).
  - `MODE_EXPLODING (223..128)`: `96`-frame death explosion before respawn/Game Over.
  - `MODE_GAME_OVER (255)`: Waits for `START`.
- **Key Functions**:
  - `game_init(GameState *g)`: Initializes a 3-life game (`guided_missile = 1` by default).
  - `game_step_frame(GameState *g, uint8_t joy, uint8_t prev_joy)`: Runs one 60 Hz tick:
    1. `update_enemies()`: Updates `rng8`, activates ship/heli movement, animates rotors/explosions, moves planes (`1 px/frame` wrapping `0..159`), and moves active ships/helis (`1 px / 2 frames` bouncing off banks via `hits_playfield_row()`).
    2. Handles mode state transitions (`GAME_OVER`, `INTRO_SCROLL`, `SCROLL_IN`, `EXPLODING`).
    3. Drains fuel (`-0x20` per frame; `2,048` frames ≈ 34.1 s full tank).
    4. Updates horizontal jet inertia (`CRISP_GB_CONTROLS`) and vertical `speed_y` (`64..254`, cruise `128`).
    5. `advance_scroll()`: Runs the 2-iteration `pos_y_lo` fractional accumulator and spawns new blocks when `world_y + VIEWPORT_HEIGHT + 24 >= top_wy`.
    6. Moves or fires missile (`6 px/frame` upward).
    7. Checks software collisions: Jet vs. Playfield (`dy0/dym/dy1`), Missile vs. Entities & Playfield, and Jet vs. Entities (refueling `+2` `fuel_hi`/frame on `OBJ_FUEL`, crashing on enemies/bridge).

---

### 5.5 `main.c` — GBDK Hardware Loop & Rendering

- **`wy_to_bg_row(block_wy, tr)`**: Maps world height to the 32-row BG ring buffer.
- **`draw_all_slots_lcd_off()`**: Used on initial boot and respawn to safely write all 6 blocks (`24` rows) while `DISPLAY_OFF`.
- **`clear_bridge_in_vram(block_wy)`**: Replaces columns `8..11` (`4×4` tiles) with `BG_TILE_WATER` when the bridge is destroyed.
- **`prepare_fuel_gauge_needle()`**: Composites the 1-px white/yellow fuel needle onto `needle_tile_top`/`needle_tile_bot` from `hud_tile_data`.
- **`render_sprites()`**: Writes Jet (`0..1`), Missile, and visible block entities into `shadow_OAM` using `+8/+16` hardware OAM offsets, `S_FLIPX` mirroring, and left/right tile swapping for 16-px mirrored sprites (`Ship`, `House`). Clears only `[spr .. prev_spr_count - 1]`.
- **`lcd_hud_isr()` / `vbl_restore_isr()`**: `LYC = 112` hides sprites under the Window HUD; VBlank restores `SHOW_SPRITES`.

---

### 5.6 `src/assets/*` — Editable 2bpp Tile Data

All 2bpp graphics follow standard DMG palette indices (`BGP_REG = 0xE4`, `OBP0_REG = 0xE4`):

| Color Index | Bits `(hi, lo)` | DMG Shade (`0xE4`) | BG / HUD Usage | Sprite Usage |
|---|---|---|---|---|
| **0** | `(0, 0)` | White (lightest) | River water, HUD digits/needle/copyright | Transparent |
| **1** | `(0, 1)` | Light Grey | Road asphalt, HUD background | Light accent |
| **2** | `(1, 0)` | Dark Grey | Riverbanks, islands, tree canopy | Jet body, fuel trim |
| **3** | `(1, 1)` | Black | Road shoulders, HUD fuel frame/labels | Enemies, houses, outlines |

---

## 6. How to Customize & Extend the Game

### 6.1 Replacing Graphics (GBTD / `png2asset`)

1. **Sprites (`src/assets/sprite_tiles.c/.h`)**:
   - Export your 8×8 sprite tiles as 2bpp C arrays (16 bytes per tile) and replace `sprite_tile_data[]`.
   - Keep color `0` as transparent.
   - If you change tile indices or multi-tile sprite layouts (e.g., making planes `16×8`), update the `SPR_*` defines in `sprite_tiles.h` and the tile selection in `main.c` (`render_sprites()`).
2. **HUD (`src/assets/hud_tiles.c/.h`)**:
   - Replace `hud_tile_data[]` with your own digits (`0..9`), blank/border tiles, `5×2` fuel gauge tiles, or copyright banner.
   - Because `prepare_fuel_gauge_needle()` reads `hud_tile_data[HUD_GAUGE_DATA_OFFSET + ...]`, any `5×2` fuel gauge artwork automatically keeps the sliding needle. Adjust `y = 4..7` / `y = 0..5` in `prepare_fuel_gauge_needle()` if your gauge interior sits at different vertical scanlines.
3. **Riverbanks, Road & Bridge (`src/assets/bg_tiles.c/.h`)**:
   - Tiles `0..27` correspond to the 28 slope/fill combinations indexed by `PAT_TO_TILE[]` in `river_map.c`. You can stylize textures (e.g., adding grass stipple inside `RIVER_PAT_0xFF` [tile `27`] or water waves inside `RIVER_PAT_0x00` [tile `0`]) without changing any code.
   - Tiles `28..31` (`ROAD_ROW_0..3`) and `32..35` (`BRIDGE_ROW_0..3`) can be redesigned freely as long as `tr = 0` is bottom and `tr = 3` is top.

### 6.2 Tuning Controls & Gameplay Constants

- **Atari vs. Crisp Controls** (`src/game_logic.c`):
  - Set `#define CRISP_GB_CONTROLS 0` to restore Atari’s exact `dx_speed += 8` ramp-up, or `1` (default) for instant GB D-pad responsiveness.
- **Default Missile Mode** (`src/game_logic.c` → `game_init`):
  - Change `g->guided_missile = 1;` to `0` if you want straight shots by default.
- **Fuel Burn & Refuel Speed** (`src/game_logic.c`):
  - Drain rate: `0x20` subtracted from `fuel_lo` per frame (~34s full tank). Increase to `0x30` for harder fuel management.
  - Refuel rate: `g->fuel_hi += 2` per frame while overlapping a fuel tank.
- **Scoring & Bonus Lives** (`src/game_logic.c`):
  - Edit `score_tens_for_obj()` (values are in units of 10 points) and `if (idx == 2 && carry > 0)` (bonus life every 10,000 points, capped at `9`).
- **Jet Position / Viewport** (`src/game_logic.h`):
  - `VIEWPORT_HEIGHT` (`112`) and `JET_SCREEN_Y` (`92`) can be adjusted together (keep `VIEWPORT_HEIGHT` a multiple of 8 matching `WY_REG` and `LYC_REG`).

### 6.3 Changing PRNG Seeds or Difficulty Curves

- **Starting Seed** (`src/river_gen.c` → `river_gen_init_new_game`):
  - Change `0x14` and `0xA8` (must not both be `0x00`) to generate completely different river campaigns!
- **Enemy Mix & Straight/Winding Alternation** (`src/river_gen.c`):
  - `ENEMY_ID_TAB[8]` controls enemy ratios; `s->level >= 3` gates when planes appear; `s->level < 5` enables `valley_width = 6`; `s->level & 1` controls straight vs. winding sections.

### 6.4 Adding Sound, Game Boy Color Palettes, or 2-Player Mode

- **Audio (DMG APU `NR10`–`NR44`)**:
  - Enable sound (`NR52_REG = 0x80; NR51_REG = 0xFF; NR50_REG = 0x77;`) and trigger effects on: missile fire (CH1 pitch sweep), bridge/enemy explosion (CH4 noise decay), refuel tick (CH1 rising tone), low-fuel alarm when `fuel_hi < 0x40`, and continuous jet engine hum on CH4 scaled by `game.speed_y`.
- **Game Boy Color (`CGB`) Support**:
  - Notice `RiverBlock` already outputs `is_bright_green` (`1` on odd levels, `0` on even levels). On GBC (`cpu_fast()`, `-Wm-yc` in `Makefile`), load 2 green palettes into BG palettes 0 and 1, and write the palette attribute to `VBK_REG = 1` alongside each streamed row in `main.c` to match Atari’s alternating bright/dark green river sections!
- **2-Player Alternating Mode**:
  - Store two copies of `{ level, random_lo_save, random_hi_save, lives, score_digits[6] }` and swap them inside `game_step_frame()` when `MODE_EXPLODING` finishes (mirroring Atari’s `SwapPlayers`).

---

## 7. Known Limitations & Technical Notes

1. **16-bit `world_y` Wrap (~10–18 Minutes Continuous Play)**:
   - `world_y` and `slots[i].world_y_bot` are `uint16_t` (`0..65,535` scanlines). Playing continuously without crashing for more than ~10 minutes at max speed (`65,535` px) will wrap `world_y` and break `>=` slot comparisons. To support marathon runs, either promote `world_y` / `world_y_bot` to `uint32_t` or subtract `0x8000` from `world_y` and all `slots[i].world_y_bot` whenever `world_y >= 0xC000` (since `0x8000` is an exact multiple of 256 px, `SCY_REG` and `wy_to_bg_row()` remain completely unaffected).
2. **Bridge Destruction Visuals**:
   - When the bridge is shot, `clear_bridge_in_vram()` immediately replaces the `4×4` bridge BG tiles with water while spawning an `8×8` explosion sprite. Expanding `render_sprites()` to draw 2–3 spread `SPR_EXPLOSION1/2` sprites across `x = 64..95` makes the bridge detonation match Atari’s `TWO_COPIES` wide explosion.
3. **1-Player Only**:
   - Currently implemented as 1-player mode; `SELECT` toggles guided missiles instead of switching game variation.

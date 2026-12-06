# Changelog

All notable changes to River Raid GB are recorded here.
Every code change, fixed problem and new feature must get an entry
(format based on [Keep a Changelog](https://keepachangelog.com/)).

## Versioning

- The version is `MAJOR.MINOR.PATCH` ([Semantic Versioning](https://semver.org/)
  style). The single source of truth is the `VERSION` file; `src/version.h` and
  the newest heading below must match it (`make check` / CI enforce this).
  - **MINOR** goes up for every change set that adds or changes features,
    graphics or behaviour (one change set = one release section).
  - **PATCH** ("revision") goes up for bug-fix-only changes and for
    changes that do not affect the game itself (developer tools such as the
    level map exporter, documentation, CI) - since 0.15.1.
  - **MAJOR** stays `0` until the game is declared feature-complete (1.0.0).
- Every CI run also has a **build number** (GitHub Actions run number). The web
  player shows `vX.Y.Z build N - <commit>`, the artifact is named
  `river_raid-vX.Y.Z-buildN-<sha>`, and the ROM contains the text
  `RIVER RAID GB vX.Y.Z <theme>`.
- Every release section lists what changed under Fixed / Added / Changed /
  Removed.
- A pull request may contain more than one release when the direction changes
  after review (PR #2: 0.10.0, then 0.11.0); each keeps its own section.
- **Fast loop (since 0.12.1)**: changes are committed straight to `main`
  with their own version + CHANGELOG / DEVLOG entry; CI publishes the new
  ROMs, the web player and the release `vX.Y.Z` within minutes. Going back
  = play an earlier version from the web player's "All versions" list (or
  its release). Pull requests stay possible for larger experiments.
- Every version also gets an entry in `docs/DEVLOG.md` (the readable story of
  the project); `make check` enforces it.
- Every CI build is published (see `tools/ci_publish.sh`):
  - GitHub releases: **one release per line**, updated by every build of
    that line: `vX.Y.Z` (one per version, builds of `main`) and `pr-P` (one
    pre-release per pull request). The assets are always the newest build;
    the release notes keep a build history table (build, version, commit,
    date, lag frames, play link).
  - Version archive of the web player: **every** build under
    `builds/<line>.build.<N>/` and in `versions.json` on the `gh-pages`
    branch, listed under "All versions" on the player page (one row per
    line, earlier builds expandable).

## [0.15.1] - 2026-12-06

Level maps for all 48 levels. Tools only - the ROM is unchanged, so this is
a revision (PATCH) bump.

### Changed
- `docs/levels/LEVELS`: `1` -> `all`. Mesut approved the level 1 map; the
  Level maps workflow now renders `level-01.png` .. `level-48.png`.
- `docs/levels/README.md` (written by `tools/export_levels.py`): only the
  table, every file name links to its PNG; the maps are no longer embedded
  one below the other.
- Versioning rule: changes that do not affect the game (developer tools,
  docs, CI) bump PATCH ("revision"), not MINOR.

### Fixed
- CHANGELOG 0.9.0 "Removed": file name `src/sprites.h` (0.15.0 push had
  `src/sprite.h`).

## [0.15.0] - 2026-12-06

Developer tool: every level exported as a PNG map, browsable in the
repository (`docs/levels/`). The ROM is unchanged.

### Added
- `tools/level_export/level_export.c`: host-only C89 program (never part of
  the ROM). It compiles the game's own `src/river_gen.c`, `src/river_map.c`
  and the generated graphics of a theme (`bg_tiles.c`, `sprite_tiles.c`,
  `theme.h`) in with `#include`, replays the generator from the seed to the
  requested level (same as the debug-menu level warp,
  `river_gen_restart_section()`), and draws the level like `main.c`:
  background tiles with the CGB palettes of `block_palette()` (road /
  bridge columns), objects at their spawn position with the sprite tiles,
  palettes, flips and offsets of `render_sprites()`. Output: PPM + one line
  of statistics (blocks, island blocks, ships, helicopters, planes, fuel,
  houses). Option `dmg` = DMG grey shades.
- `tools/export_levels.py`: builds the helper with the host compiler
  (`--cc`, default `$CC` / `cc`), runs it per level, writes
  `docs/levels/level-NN.png` (PNG with Python's `zlib`, no Pillow needed),
  `docs/levels/levels.json` (statistics, merged across runs) and the index
  page `docs/levels/README.md` (table + every map). Options `--levels`
  (`all`, `1`, `1-5,12`), `--theme`, `--scale` (default 2), `--dmg`,
  `--out`.
- `make levels [LEVELS=1] [SCALE=2] [THEME=original]`.
- `make test`: strict C89 syntax check of the exporter.
- `.github/workflows/levels.yml` ("Level maps"): renders the maps with
  `make levels` and commits them to `docs/levels/` on `main` (commit message
  `Level maps: ... [skip ci]`, so the ROM build does not run again). Which
  levels: `docs/levels/LEVELS` (or the input of a manual run). Runs when the
  level list, the exporter, the generator / tile mapper, `config.h` or the
  graphics change. (The maps are made in CI because the tool that pushes
  this repository can only send text files.)
- `docs/levels/LEVELS` = `1`: first run renders only level 1 (33 blocks:
  start road + 32 generated blocks up to the closing bridge, 320 x 2112 px
  at scale 2) for Mesut to check; after approval it becomes `all`.

### Image layout
- Bottom = the starting road / bridge of the level, top = the bridge that
  ends it (the jet flies upwards); 32 px per block, 160 px wide (x2).
- Ships, helicopters and planes move during play; the map shows where they
  appear.

### Changed
- README: "Level Maps" section, `make levels`, CI section, directory tree,
  known limitation 9 (the exporter mirrors the drawing code of `main.c`);
  the intro line no longer says "both graphics themes" (only the original
  ROM is released since 0.14.0).
- Pushed to `main` in 3 commits; only the last one passes `make check`.

## [0.14.0] - 2026-12-05

The `cute` graphics theme leaves the build and release pipeline. Its
sources stay in the repository and still build locally.

### Changed
- CI (`.github/workflows/build.yml`) builds only `river_raid.gb` (original
  theme); `river_raid_cute.gb` is no longer built, profiled, previewed or
  copied into the web player.
- `make check` / `gen_assets.py --check` still verify the generated assets of
  **every** theme, and `make test` still syntax-checks the cute assets, so the
  cute sources stay buildable (`make THEME=cute`).
- Graphics preview in CI: `ci/assets-original.png` only.
- `tools/ci_publish.sh`: releases carry only `river_raid-<tag>.gb`; the
  version archive (`versions.json`) lists only the original ROM for new
  builds; release notes no longer mention the cute ROM / `?theme=cute`;
  back-fill of older versions builds only the original theme.
- Web player: the "Graphics: Original / Cute" switch is gone. `?theme=cute`
  still plays the cute ROM of archived builds up to v0.13.0 from the
  "All versions" list (those files are kept on `gh-pages`).
- PR comment: no cute play / preview links.
- README: cute theme marked as local-only (themes table, CI steps, releases,
  web player, known limitations).

### Unchanged
- `art/cute/`, `src/assets/cute/`, `THEMES = original cute` in the
  `Makefile`, `make THEME=cute`.
- Earlier releases (v0.11.0 - v0.13.0) keep their `river_raid_cute-*.gb`
  assets.

## [0.13.0] - 2026-12-05

Developer tools: one configuration file for every tunable value, and an
in-game debug menu on SELECT with cheats, an autopilot and a level warp.
All debug code lives in `src/debug/`; the game rules in `game_logic.c` only
got a few marked `DEBUG HOOK` checks that are compiled out with `make DEBUG=0`.

### Added
- `src/config.h`: all game settings with their defaults and a description
  (controls, jet start x, speeds, missile speed, fuel drain / refuel /
  low-fuel warning, start / maximum lives, score per object, level seed,
  bridge flash length, debug switches, autopilot and bank-guard tuning).
  Values marked `[ATARI]` are the original Atari 2600 values. Every value can
  also be overridden at build time: `make CFG="-DCFG_START_LIVES=5"`.
- Debug menu (`src/debug/debug_menu.c`), opened with **SELECT** (web player:
  **Tab**). Pauses the game, mutes the sound, hides the sprites and shows
  the menu under the live HUD. Info lines: version, level, section block,
  lag frames since power-on. Items (UP / DOWN choose, LEFT / RIGHT / A
  change, B / SELECT / START close):
  - `GOD MODE`: the jet cannot die. Enemies, fuel depots and bridges it
    touches explode and score like a missile hit; banks, islands and an empty
    tank are harmless.
  - `BANK GUARD`: banks and islands push the jet back into the water (up to
    `CFG_BANK_GUARD_RANGE` = 12 px per frame, river-centre side first, so at
    an island fork it keeps to one channel).
  - `AUTOPILOT`: flies by itself. Steers to the middle of the free water
    `CFG_AUTOPILOT_LOOKAHEAD` (20) lines ahead, picks a channel at islands,
    heads for fuel depots below `CFG_AUTOPILOT_FUEL_SEEK` (0x90), keeps
    firing, takes off, and presses START on the title / game-over screen.
    Without god mode it also slows down and side-steps enemies closer than
    `CFG_AUTOPILOT_DODGE` (40) lines. A D-pad direction from the player
    overrides its steering for that frame.
  - `INF FUEL` (tank stays full), `INF LIVES` (respawns cost no jet; with 0
    jets left the game goes on), `FREEZE FOES` (ships, helicopters and planes
    stop), `RAPID FIRE` (missile flies at `CFG_RAPID_MISSILE_SPEED` = 12 px
    per frame instead of 6, i.e. twice the shots), `SLOW MOTION` (OFF / 1/2 /
    1/4 speed).
  - `WARP LEVEL < nn >`: LEFT / RIGHT choose 1..48, A restarts at the start
    of that level (score and jets kept, the warp costs no jet; on the title
    or game-over screen a new game starts there).
  - `MISSILE GUIDED / STRAIGHT` and `PLAYERS 1P / 2P` (the old SELECT
    functions; players only between games).
  - `WATCH MODE`: one switch for god mode + bank guard + autopilot +
    infinite fuel + infinite lives - the jet flies through the levels on its
    own.
- `src/debug/cheats.c/.h`: cheat flags, autopilot, bank guard, slow motion,
  level warp. No GBDK calls, so the host tests run it unchanged.
- `src/debug/debug_font.c/.h`: original 5x7 font (space, 0-9, A-Z,
  `< > - . : / + =`), 45 tiles at BG slots 76..120, expanded from 1 bpp at
  boot in the HUD text colours.
- `make DEBUG=0`: release build without the menu and without any debug code
  (SELECT then works as before: 1P / 2P on the title, guided / straight
  missile in flight). Default is `DEBUG=1`, also for the web player.
- Host test `[11]`: watch mode from the title screen for 60,000 frames
  (reaches level 48, 0 deaths), guarded autopilot with infinite lives and no
  god mode (reaches level 11), warp to level 2 identical to the golden level
  2 start (house x=124) and to every level 1..48, infinite fuel, god mode
  on an empty tank, freeze, rapid fire, slow motion, SELECT filtered.
- `make test` also syntax-checks `src/debug/` and a `DEBUG=0` build.

### Changed
- **SELECT opens the debug menu** in the default build; the 1P / 2P and
  missile-mode toggles moved into the menu (`make DEBUG=0` restores the
  Atari SELECT behaviour). The game logic still handles SELECT itself, so
  host tests `[7]` / `[8]` are unchanged.
- Hard-coded values in `game_logic.c`, `river_gen.c` and `sound.c` now come
  from `src/config.h` (same defaults, all tests unchanged).
- `game_logic.c`: missile-hit code moved into `destroy_entity()` (shared
  with god-mode ramming); `hits_playfield_row()` is public as
  `game_hits_playfield_row()`; new `game_respawn()`; `GameState` got
  `cheats` and `pre_collision_hook` (both 0 in normal play).
- `main.c`: raw joypad (`prev_pad`, menu) separated from the game's joypad
  (`prev_joy`, after `cheats_input()`); menu frames are not counted as lag
  frames.
- Web player: SELECT row of the key table explains the menu.
- README (debug menu, configuration, tests, VRAM / window layout, directory
  tree) and `Technical.md` (new Stage 9 section) updated.
- Pushed to `main` in 8 commits; only the last one passes `make check`, the
  CI runs of the earlier parts stop at the version check and publish nothing.

## [0.12.4] - 2026-12-04

Back-fill of v0.10.0, step 3: the real cause.

### Fixed
- `builds/_logs/backfill-0.10.0-release.log` (0.12.3): GitHub answers
  `HTTP 403: Resource not accessible by integration` to the tag for commit
  `c767b2c`, and a git push of the tag is refused with "refusing to allow a
  GitHub App to create or update workflow `.github/workflows/build.yml`
  without `workflows` permission". The CI token (`GITHUB_TOKEN`) can never
  get that permission, so the tag cannot be created by CI. The pushed-tag
  fallback of 0.12.3 is removed.
- v0.10.0 is now archived in the web player anyway ("All versions", linked to
  its commit), even without a GitHub release.

### Added
- Back-fill fills a release that was created by hand: if release `vX.Y.Z`
  exists but has no ROM, the next `main` build uploads the files and writes
  the notes. One manual step for v0.10.0: create release `v0.10.0` on
  github.com with target commit `c767b2c`.

## [0.12.3] - 2026-12-04

Back-fill of v0.10.0, second step.

### Fixed
- The 0.12.2 back-fill log (`builds/_logs/backfill-v0.12.2.build.31.txt`)
  showed that v0.10.0 builds fine but `gh release create --target c767b2c`
  fails. The release step now saves the `gh` output
  (`builds/_logs/backfill-<version>-release.log`) and, if creating the tag
  through `--target` is refused, pushes the tag with git and creates the
  release on that tag (`--verify-tag`).

## [0.12.2] - 2026-12-04

Back-fill diagnostics: v0.10.0 is still not released after the 0.12.1 fix, so
every back-fill attempt is now recorded where it can be read without the
Actions logs.

### Fixed
- Back-fill of older versions: `make` and `gh release create` inside the loop
  no longer read from stdin.

### Added
- Back-fill log on `gh-pages`: `builds/_logs/backfill-<build id>.txt` (one line per
  attempt: build id, version, released / failed and why) and
  `builds/_logs/backfill-<version>.log` (full `make` output of a failed build).
- CI results of 0.12.1: builds 29 and 30 released `v0.12.1` with **0 lag
  frames** on DMG and CGB; the old pre-release `v0.12.0-pr.3.build.26` was
  removed automatically and its build is listed under the `pr-3` line.

## [0.12.1] - 2026-12-04

Tidy Releases tab: one release per version and one pre-release per pull
request, each with a build history. PR #3 (0.12.0) was merged before these
commits, so they ship as 0.12.1.

### Changed
- **Fast loop**: changes go straight to `main` (no pull request needed), so
  every requested change is built, released and playable in the web player
  a few minutes after the commit; earlier versions stay one click away in
  "All versions".
- CI concurrency: `main` builds are queued instead of cancelled (a cancelled
  run could leave the release of a version deleted but not yet recreated);
  pull request builds still cancel older runs of the same PR.
- **GitHub releases from CI, one per line** (`tools/ci_publish.sh`): `main`
  builds update the release `vX.Y.Z` of their version (marked latest), pull
  request builds update the pre-release `pr-P` of their PR. Every build
  replaces the assets and moves the tag to the new commit, so the Releases
  tab gets one entry per version / PR instead of one per push (0.12.0:
  `vX.Y.Z`, `vX.Y.Z-build.N`, `vX.Y.Z-pr.P.build.N`).
- Release notes: newest build / commit, play links, a **build history**
  table carried over from build to build (build id with play link, version,
  commit, date, DMG/CGB lag frames), the CI frame-timing table and the
  version's CHANGELOG section (GitHub's generated change list was dropped).
- New release asset `BUILD-INFO.txt` (build, commit, date, lag frames).
- Web archive ids are `<line>.build.<N>` (`builds/<line>.build.<N>/`). The
  "All versions" list on the player page shows one row per line (version,
  PR or back-filled version) with its newest build and lag frames, and a
  "+ N earlier builds" toggle for the rest; `?build=` takes a build id or a
  line.
- `tools/site.py`: `history` (carry the build history table), `lag` (lag
  frames from the CI profile); `versions.json` entries get `line` and `lag`.
  Entries written by 0.12.0 are mapped to their line when the index is
  loaded (`v0.12.0-pr.3.build.26` -> `pr-3`, linked to PR #3).

### Fixed
- **Back-fill skipped v0.10.0** on the first `main` build: the
  `tools/history.txt` loop read its lines from stdin, which the commands in
  the loop could consume. The list is now read on its own file descriptor;
  the next `main` build releases the missing v0.10.0.
- **Old per-build releases stayed behind**: `main` builds now delete every
  old-style per-build release (`vX.Y.Z-build.N`, `vX.Y.Z-pr.P.build.N`, e.g.
  `v0.12.0-pr.3.build.26`), PR builds those of their own PR. Their builds
  stay playable in the web archive.

## [0.12.0] - 2026-12-04

Build tracking and repository quality: every build is kept, released and
playable, and the web player never uses a cached ROM. (Release naming as
shipped in 0.12.0; replaced by one release per line in 0.12.1.)

### Added
- **GitHub releases for every CI build** (`tools/ci_publish.sh`): `main`
  builds are releases (`vX.Y.Z`, then `vX.Y.Z-build.N`), pull request builds
  are pre-releases (`vX.Y.Z-pr.P.build.N`). Assets: `river_raid-<tag>.gb`
  (original theme), `river_raid_cute-<tag>.gb` (cute theme),
  `river_raid-<tag>-debug-symbols.zip` (`.map` / `.noi`),
  `river_raid-<tag>-web-player.zip`, `assets-original.png`, `assets-cute.png`,
  `CHANGELOG.md`, `DEVLOG.md`. Release notes: build / commit info, play links,
  the CI frame-timing table, this version's CHANGELOG section and GitHub's
  generated list of changes.
- **Back-fill releases** for versions that were never released:
  `tools/history.txt` lists 0.9.0 (`fe37696`), 0.10.0 (`c767b2c`) and 0.11.0
  (`ae277dc`); CI on `main` builds each missing one from its commit and
  releases it once.
- **Version archive in the web player**: every build is stored on `gh-pages`
  under `builds/<tag>/` and listed in `versions.json`. The bottom of the
  player page shows "All versions" (tag, release / PR / history, date, commit,
  summary) with a play button per ROM (`index.html?build=<tag>&theme=...`),
  download links, changelog and release links.
- **ROM check on the player page**: the page downloads the ROM itself and
  shows its version tag (`RIVER RAID GB vX.Y.Z <theme>`), size and SHA-256.
- `docs/DEVLOG.md`: development log from the first stages to now, with open
  items; published as `DEVLOG.txt` next to the player and in every release.
- `tools/site.py`: binjgb patch, CHANGELOG section extraction, version index.
- PR comment and job summary link the release / pre-release of the build.

### Changed
- **The ROM is never taken from the browser cache.** binjgb's `simple.js` is
  patched by CI (`tools/site.py patch-binjgb`, fails the build if binjgb's
  code changes): the ROM URL comes from `play.html?rom=...` and is fetched with
  `cache: 'no-store'` and a unique `nocache=<time>` query, on every page load.
  `play.html` loads `binjgb.js` / `simple.js` with a unique query, the player
  iframe gets a unique URL, both pages send no-cache meta tags, and
  `versions.json` is fetched with `no-store` as well.
- One player page for both themes and all archived builds (`play.html?rom=`);
  `play-cute.html` / `simple-cute.js` are gone.
- CI checks out the PR branch head instead of GitHub's temporary merge commit
  and fetches the full history (needed for releases and back-fill).
- `tools/check_version.py` / `make check` also require a `docs/DEVLOG.md`
  entry for the current version.

### Fixed
- **Last lag frame of v0.11.0** (CGB, one frame at 156 / 154 scanlines when a
  BG row was written in VBlank and the next row was built in the same
  iteration): `main.c` now starts no heavy job (row build, HUD preparation) in
  an iteration whose VBlank already wrote a BG row. A 4-row block now streams
  in about 8 frames; it spawns 24 px (12 frames at top speed) above the
  screen, so rows are still written before they become visible. CI (PR #3
  build 26 and `main` build 27): **0 lag frames** on DMG and CGB.

## [0.11.0] - 2026-12-04

Graphics themes. Review of 0.10.0: the goal was to keep the Atari 2600 look and
solve the single-colour ("mono") sprites, not to replace the artwork. The
original Atari River Raid draws every object with one colour **per scanline**
(e.g. helicopter: tan rotor, dark green body, navy stripe); the Game Boy port
had copied the Atari shapes but drew them in a single colour, some of them
wrong (enemy jet upside down, missing rows). 0.11.0 brings back the Atari
artwork with its per-line colours as the default **original** theme and keeps
the 0.10.0 artwork as the selectable **cute** theme.

### Added
- **Graphics themes**, selected at build time: `make` (= `make THEME=original`)
  builds `river_raid.gb`, `make THEME=cute` builds `river_raid_cute.gb`. A theme
  is a directory `art/<theme>/` with `sprites.txt`, `background.txt` and
  `palettes.txt`; the HUD (`art/hud.txt`) is shared.
- **`original` theme** (`art/original/`), redrawn for the Game Boy in the style
  of the Atari 2600 version (similar shapes, Atari-like colour bands):
  - player jet and banking jet: yellow, Atari shapes; crash debris with the
    Atari row colours (yellow / brown / blue)
  - missile: 1 px yellow line like the Atari M0 (was a 2 px bar)
  - helicopter: tan rotor (two rotor frames), dark green body, navy stripe,
    skid
  - enemy jet: three Atari blues, now the right way up and complete (0.9.0
    showed it upside down with two rows missing)
  - tanker: black cabin, red-brown hull, light blue waterline
  - fuel depot: red and white bands, the letters F U E L are holes so the river
    shows through (Atari look)
  - house and tree: white house with black roof and windows showing the bank,
    green tree with olive trunk below it (each half with its own CGB palette)
  - explosions: yellow and light-green Atari explosion frames
  - road: green bank strip, dark grey edges, grey asphalt, yellow centre line
    (Atari `RoadColorTab`)
  - bridge: brown posts and rails, olive / dark olive planks, water above and
    below (Atari bridge sprite), with its own CGB palette
  - banks flat green like the Atari (no texture), river Atari blue, HUD Atari
    grey with yellow digits
- **Bridge end tiles**: `BG_TILE_BRIDGE_L_BASE` (36..39) and
  `BG_TILE_BRIDGE_R_BASE` (40..43) so the bridge posts can be drawn at both
  ends; `BG_TILE_COUNT` 36 -> 44 (HUD tiles move to VRAM slots 44..75).
  `river_build_tile_row()` writes them in columns 8 and 11 (host test `[3]`).
- **CGB bridge palette** `PAL_BRIDGE`: road rows write it into the attribute
  map for columns 8..11; it is also flashed when the bridge is hit.
- `src/assets/palettes.h` (palette slots shared by all themes) and generated
  `src/assets/<theme>/theme.h` (colours, house tile palettes, `THEME_NAME`).
- Web player: theme switch (`?theme=cute`), both ROMs downloadable, one graphics
  preview per theme (`ci/assets-original.png`, `ci/assets-cute.png`).
- CI builds and publishes both ROMs and checks each ROM's version + theme tag;
  `make test` syntax-checks `main.c` and the assets of every theme.

### Changed
- The 0.10.0 artwork moved unchanged to `art/cute/` (palettes to
  `art/cute/palettes.txt`); its bridge is now drawn as one 32 px picture.
- `tools/gen_assets.py`: theme support (`--theme`, `--preview-dir`), palette
  files, repeated tile names allowed when identical (shared bridge tiles).
- CGB palettes moved from `src/main.c` to the theme files. BG palette order: 0
  bright section, 1 dark section, 2 road, 3 bridge, 4 HUD gauge, 5 HUD text.
- The ROM version tag is `RIVER RAID GB vX.Y.Z <theme>`.
- The default `make` output and the main web player use the `original` theme.

### Fixed
- **Stutter regression of 0.10.0** (CI: 3 lag frames, worst frame 161 / 154
  scanlines): the house/tree drawing in `render_sprites()` used two extra locals
  and run-time palette choices on every visible house. It now uses constant
  sprite attributes per case and no extra locals.

### Removed
- `src/assets/bg_tiles.c`, `src/assets/sprite_tiles.c` (now per theme under
  `src/assets/<theme>/`), `art/sprites.txt`, `art/background.txt` (moved to
  `art/cute/`).

## [0.10.0] - 2026-12-04

Graphics overhaul (kept as the `cute` theme since 0.11.0). Before this release several sprites were drawn in a single
colour (enemy jet, helicopters, ship, explosions, house roof: all colour 3), the
player jet only used colour 2, and on Game Boy Color the enemies used a dark navy
palette that almost disappeared on the blue river.

### Fixed
- **Single-colour sprites.** Every sprite now uses all three sprite colours
  (light / mid / dark outline), so objects have shading and stay visible on both
  the river and the banks, on DMG and on CGB.
- **Enemies nearly invisible on CGB.** The ship, helicopter and enemy jet shared
  one dark navy palette on the blue water. They now have their own palettes:
  tanker (white deck, red stripe, dark hull), helicopter (light canopy, olive
  body), enemy jet (white / light grey, navy outline).
- **Odd-looking objects.** Redrawn: enemy jet (was an unreadable shape), tanker,
  helicopter with two rotor frames, fuel depot (cleaner `FUEL` lettering in a
  framed tank), house (roof, wall, window, door), explosions (yellow core, orange,
  red), player jet crash debris, missile (light tip).
- **House and tree were one orange blob on CGB.** The tree was coloured with the
  house palette. House and tree are now separate 8 px columns with their own CGB
  palettes (house palette 3, new tree palette 7); mirrored houses swap them.
- **Road centre line and bridge gaps were river-blue on CGB** (they used colour 0,
  the water colour). Road rows now use a dedicated road palette: grey asphalt,
  yellow centre dashes and bridge railings, dark edges. A shot bridge still turns
  into water because colour 0 of the road palette is the river blue.
- **HUD text hard to read on the original Game Boy** (white digits on light grey).
  Score, lives, logo, `!` and `P` are now drawn in colour 3: black on DMG, and
  still yellow on CGB through a separate HUD text palette (window rows 0 and 3);
  the fuel gauge rows keep their palette (black frame, yellow needle).

### Added
- **Editable artwork** in `art/` (`sprites.txt`, `background.txt`, `hud.txt`):
  ASCII pictures with a 4-character colour legend; multi-tile objects (jet,
  ship, fuel, house) are drawn as one picture.
- **`tools/gen_assets.py`**: generates `src/assets/bg_tiles.c`,
  `sprite_tiles.c` and `hud_tiles.c` from `art/`, checks them (`--check`) and
  renders a DMG + CGB preview screen (`--preview`). The 28 river/island tiles are
  still generated from their bank patterns (bit-identical shapes to 0.9.0) and
  get a grass-tuft texture (`BANK_TEXTURE`, colour 1).
- **Bank texture**: small grass tufts on banks, islands and the grass strip above
  the road (colour 1 of the section palette).
- **Bridge railings** at the top and bottom of the bridge deck, so the bridge
  stands out from the road.
- **CGB palettes**: road (BG 2), HUD text (BG 4), helicopter (OBJ 5), enemy jet
  (OBJ 6), tree (OBJ 7); the bridge-hit flash now also flashes the road.
- **Versioning**: `VERSION`, `src/version.h`, version tag string in the ROM,
  `tools/check_version.py`, `make check` / `make assets` targets.
- **CI**: version + generated-asset check step, graphics preview
  (`ci/assets.png` on the web page), version and build number in the web page,
  artifact name and PR comment, `CHANGELOG.txt` published next to the player,
  check that the ROM contains its version tag.

### Changed
- CGB BG palette order: 0 bright section, 1 dark section, 2 road, 3 HUD gauge,
  4 HUD text (was: 0, 1, 2 = HUD).
- `block_palette()` in `main.c` takes the tile row: road rows `tr` 0..2 use the
  road palette, the top row (grass strip / water above the bridge) keeps the
  section palette.
- `src/assets/*.c` are now generated files; edit `art/*.txt` instead.
- Tile indices, sizes and the `river_map.c` mapping are unchanged, so game logic,
  collisions and the host tests are not affected.
- `README.md`: new "Graphics & Palettes" and "Versioning" sections, updated
  colour table, customization guide and directory tree.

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

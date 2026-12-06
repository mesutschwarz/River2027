# River Raid GB - Development log

The story of the project in order: what was done, why, what we measured and
what is still open. `CHANGELOG.md` lists every change per version in detail;
this log is the readable "how we got here". Every release gets an entry here
(`make check` fails if the current version is missing).

Where to find a build of any stage:
- **GitHub releases**: one release per version (`vX.Y.Z`, builds of `main`)
  and one pre-release per pull request (`pr-P`), always holding the newest
  build (ROM, debug symbols, graphics previews, the web player, the
  changelog) plus a build history table of every build of that line.
- **Web player, "All versions"** at the bottom of
  https://mesutschwarz.github.io/River2027/ - every single build, playable in
  the browser (`?build=<build id>` or `?build=<version / pr-P>`).
- **Level maps**: `docs/levels/` - every level as a PNG (since v0.15.0).

---

## Before v0.9.0 - Stages 1-8 (until 2026-11-28)

The port was developed in an AI Studio chat (exported as `chat.md`) in eight
stages; `Technical.md` is the hand-off document of that work. Result: the
Atari 2600 level generator (16-bit LFSR, section checkpoints, island state
machine, object placement) ported to C and mapped onto Game Boy tiles, a
playable GBDK-2020 build with sprites and a Window HUD. Last commit of this
phase: `13bd0c0` "History".

Known problems at the end of this phase (found in the 2026-12-03 review): the
jet exploded right after take-off, visible stutter, the fuel needle moved in 8
steps instead of 32, C99 code in a C89 project, no tests in the repository,
dead files and build outputs committed.

## v0.9.0 - 2026-12-03 - "make it work" (PR #1)

- Fixed the take-off crash (the start road carried a collidable bridge).
- Stutter: measured with a new PyBoy frame profiler in CI - **129 lag frames
  per 3,600 frames -> 0**. Tile-row builder only computes the edge columns,
  direct `shadow_OAM` writes, one heavy CPU job and one VRAM job per frame.
- Added sound, 2-player mode, title screen, Game Boy Color palettes, Atari
  `MaxOut`, `world_y` rebase, wide bridge explosion.
- Host test suite `[1]`-`[10]` (generator proven bit-identical to the frozen
  reference over 3,000,000 blocks), GitHub Actions: GBDK build, profile, web
  player (binjgb) on GitHub Pages.

## v0.10.0 - 2026-12-04 - first graphics pass (PR #2, first half)

Goal stated by Mesut: "some graphics are single-colour, some look odd - fix
them". Misread as "redraw everything": new shaded Game Boy-style artwork,
editable ASCII art in `art/` + `tools/gen_assets.py`, versioning
(`VERSION`, `make check`). The art looked nice but was not what was asked
for, and CI showed **3 lag frames** again (worst frame 161 / 154 scanlines).

## v0.11.0 - 2026-12-04 - Atari look back, themes (PR #2, second half)

Mesut's feedback: keep the new artwork as an extra, but the real goal is the
original Atari look without the single-colour sprites; he supplied the Atari
sprite sheet. Analysis of the sheet: the Atari colours every object per
scanline, the Game Boy port had copied the shapes in one colour (enemy jet
even upside down). Result:
- **Graphics themes**: `original` (default, Atari-style, per-object 3-colour
  palettes following the Atari colour bands, bridge end tiles + bridge
  palette) and `cute` (the v0.10.0 art, `make THEME=cute`).
- House drawing simplified: lag frames **3 -> 1** (CGB only, one frame at
  156 / 154 scanlines while building and writing a BG row).

## v0.12.0 - 2026-12-04 - tracking every build (repo quality)

Mesut's request: the web player must never play a cached ROM, every update
must appear in GitHub releases with all ROMs, older versions must stay
playable, and the whole progress must be recorded everywhere.
- Web player: ROM always downloaded fresh (`cache: no-store` + unique URL),
  the page shows the ROM's version tag, size and SHA-256 so a stale ROM is
  visible immediately; player scripts are loaded with a unique URL too.
- Every CI build is published to GitHub releases and to the version archive
  (`builds/<id>/`, `versions.json`), listed at the bottom of the player page
  with "play" and download links.
- PR #3 build 26 and the first `main` build 27: 0 lag frames on DMG and
  CGB (worst frame 139 / 154 scanlines). Released as `v0.12.0`, back-fill
  released `v0.9.0` and `v0.11.0`.
- Older versions 0.9.0, 0.10.0 and 0.11.0 are built from their commits and
  released once (`tools/history.txt`).
- This development log; `make check` requires an entry for every version.
- Performance: no second heavy job in a frame that already wrote a BG row
  (targets the last CGB lag frame of v0.11.0; see the CI frame-timing table).

## v0.12.1 - 2026-12-04 - one release per version / PR

The first CI run of PR #3 showed that one release per push would flood the
Releases tab. Mesut: "keep the history, but no mess". PR #3 was merged
before the fix landed, so it ships as 0.12.1:
- Releases are now one per line: `vX.Y.Z` per version (builds of `main`),
  `pr-P` per pull request, updated by every build. The notes carry a build
  history table (build, commit, date, lag frames, play link).
- The web archive still keeps every build, grouped by line in the "All
  versions" list with earlier builds folded away.
- Old per-build releases (`v0.12.0-pr.3.build.26`) are removed
  automatically; their builds stay playable.
- Fixed: the back-fill skipped v0.10.0 (the history list was read from
  stdin inside a loop whose commands could consume it).
- Mesut asked for speed: every requested change should be playable as fast
  as possible, with every step recorded; if a change is not liked, we go
  back to the previous version. From now on changes are committed straight
  to `main` (own version, CHANGELOG + DEVLOG entry); CI releases them and
  updates the web player within minutes. `main` builds queue instead of
  cancelling each other. (The PR form for these changes failed to open, so
  this release is the first one committed directly to `main`.)

## v0.12.2 - 2026-12-04 - back-fill diagnostics

First release in the fast loop. 0.12.1 worked on `main` (builds 29 and 30,
0 lag frames, one `v0.12.1` release with build history, old PR release
removed), but v0.10.0 was still not back-filled - so the stdin theory was not
the (only) cause. The Actions logs are not readable from here, so every
back-fill attempt now writes its result (and the full `make` output on
failure) to `builds/_logs/` on `gh-pages`.

## v0.12.3 - 2026-12-04 - back-fill of v0.10.0, step 2

The new log paid off at once: `v0.10.0 FAILED: gh release create`. The ROM
of v0.10.0 builds (it is already playable in the web archive under
`builds/v0.10.0/`), only the GitHub release is refused. 0.12.3 records the
`gh` error and falls back to pushing the tag with git first.

## v0.12.4 - 2026-12-04 - back-fill of v0.10.0, step 3

The 0.12.3 log showed the real cause: GitHub does not let the CI token create
a tag on commit `c767b2c` (403, missing `workflows` permission - the old
commit carries a different workflow file). No CI change can fix that, so
v0.10.0 is now listed in the web player's version archive without a release,
and the back-fill fills the release once Mesut creates it by hand (one time,
on github.com: release `v0.10.0`, target `c767b2c`).

## v0.13.0 - 2026-12-05 - developer tools: config file and debug menu

Mesut asked for developer-focused tools: one file with every tunable value
and its default, and a SELECT debug menu with info and cheats - above all a
mode where the jet cannot die, stays inside the river and flies itself, to
watch it on autopilot. Debug code had to stay out of the game mechanics.

- `src/config.h` collects all values (`CFG_*`) with descriptions; the game
  code uses them instead of literal numbers. Defaults unchanged, so all
  Atari golden tests still pass.
- `src/debug/` holds everything else: `cheats.c` (rules, autopilot, warp -
  host-testable) and `debug_menu.c` (GBDK user interface, own 5x7 font).
  `game_logic.c` only reads `GameState.cheats` at six places marked
  `DEBUG HOOK` and calls one hook before the collision checks.
  `make DEBUG=0` removes all of it.
- Measured on the host (test `[11]`): **WATCH MODE** starts the game from
  the title by itself and flies 60,000 frames (about 17 minutes) up to
  level 48 with 0 deaths. Autopilot + bank guard **without** god mode
  reaches level 11 in 30,000 frames (it still dies to enemies and runs dry
  now and then). The level warp produces exactly the generator state of
  flying there (level 2 starts with the golden house x=124).
- Menu frames are not counted as lag frames; the CI profiler never presses
  SELECT, so the performance numbers stay comparable.
- Pushed to `main` in 8 commits (the tool can only send a few files per
  commit); only the last one passes `make check`, the CI runs of the
  earlier parts stop there and publish nothing.

## v0.14.0 - 2026-12-05 - cute theme out of CI

Mesut: keep the cute sources, but take them out of build and release.
CI now builds, profiles, previews, releases and publishes only the
original theme. The cute art stays in `art/cute/`, its generated files are
still checked by `make check` / `make test`, and `make THEME=cute` still
builds it locally. Releases and archived builds up to v0.13.0 keep their
cute ROMs (playable with `?theme=cute` from "All versions").

## v0.15.0 - 2026-12-06 - level maps as PNG

Mesut asked for a separate tool that exports every level as one PNG,
browsable in the repository. `tools/export_levels.py` (`make levels`)
builds a small host program, `tools/level_export/level_export.c`, which
`#include`s the game's own generator, tile mapper and generated graphics,
so the maps are exactly what the ROM produces - nothing is re-implemented
except the drawing that lives in `main.c` (GBDK-only). Maps go to
`docs/levels/` with an index page (`docs/levels/README.md`) and
`levels.json` statistics. A small workflow (`levels.yml`) renders them in
CI and commits them to `main`; `docs/levels/LEVELS` says which levels.

First run: level 1 only, for Mesut to check (33 blocks, 5 ships,
8 helicopters, 8 fuel depots, 10 houses, no islands - odd levels are the
straight river). After approval: all 48 levels (`docs/levels/LEVELS` =
`all`). The ROM itself is unchanged in this version.

## v0.15.1 - 2026-12-06 - all 48 level maps

Mesut approved the level 1 map. `docs/levels/LEVELS` is now `all`, so CI
renders every level into `docs/levels/`. The index page lists the maps in
a table with links instead of showing all 48 images. From now on, changes
that do not touch the game (tools, docs, CI) only bump the revision
(PATCH).

---

## Open items

- Lag frames: 0 on DMG and CGB since v0.12.0 (PR #3 build 26) - keep watching the
  build history column after every change.
- Play-test on a real Game Boy / accurate emulator by Mesut (feel of the
  controls, speed, sound).
- Check the facing of the enemy jet and the tanker against the Atari version.
- Sound is a Game Boy approximation; a register-level port of the Atari
  `DoSound` routine is still open.
- Profiler coverage of later levels (the scripted player dies early) - the
  0.13.0 watch mode could drive a later-level profile run.
- Debug menu: try on hardware / binjgb (font readability on DMG, CGB
  colours, Tab key in the browser).
- v0.10.0 release: Mesut creates release `v0.10.0` (target `c767b2c`) once on
  github.com; the next `main` build adds the files (0.12.4).

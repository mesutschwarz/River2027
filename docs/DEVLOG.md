# River Raid GB - Development log

The story of the project in order: what was done, why, what we measured and
what is still open. `CHANGELOG.md` lists every change per version in detail;
this log is the readable "how we got here". Every release gets an entry here
(`make check` fails if the current version is missing).

Where to find a build of any stage:
- **GitHub releases**: one release per version (`vX.Y.Z`, builds of `main`)
  and one pre-release per pull request (`pr-P`), always holding the newest
  build (both ROMs, debug symbols, graphics previews, the web player, the
  changelog) plus a build history table of every build of that line.
- **Web player, "All versions"** at the bottom of
  https://mesutschwarz.github.io/River2027/ - every single build, playable in
  the browser (`?build=<build id>` or `?build=<version / pr-P>`).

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
- First CI run of PR #3 (build 26): 0 lag frames on DMG and CGB, but one
  release per push would flood the Releases tab. Mesut: "keep the history,
  but no mess". So releases became one per line (`vX.Y.Z` per version,
  `pr-P` per pull request), updated by every build, with a build history
  table in the notes; the web archive still keeps every build, grouped by
  line with earlier builds folded away.
- Older versions 0.9.0, 0.10.0 and 0.11.0 are built from their commits and
  released once (`tools/history.txt`).
- This development log; `make check` requires an entry for every version.
- Performance: no second heavy job in a frame that already wrote a BG row
  (targets the last CGB lag frame of v0.11.0; see the CI frame-timing table).

---

## Open items

- Lag frames: 0 on DMG and CGB since PR #3 build 26 - keep watching the
  build history column after every change.
- Play-test on a real Game Boy / accurate emulator by Mesut (feel of the
  controls, speed, sound).
- Check the facing of the enemy jet and the tanker against the Atari version.
- Sound is a Game Boy approximation; a register-level port of the Atari
  `DoSound` routine is still open.
- Profiler coverage of later levels (the scripted player dies early).

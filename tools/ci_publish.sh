#!/usr/bin/env bash
# CI publishing: GitHub releases + web player version archive on gh-pages.
#
# Called by .github/workflows/build.yml after the ROMs, previews and the web
# player (_site/) were built.
#
# GitHub releases - ONE release per line, updated by every build of that line:
#     push to main : vX.Y.Z   one release per version (marked "latest")
#     pull request : pr-P     one pre-release per pull request
#   Every build replaces the assets and moves the tag to the new commit; the
#   release notes keep a "Build history" table with one row per build (commit,
#   date, lag frames, play link), so nothing is lost and the Releases tab stays
#   tidy. Old-style per-build releases (vX.Y.Z-pr.P.build.N, vX.Y.Z-build.N)
#   of the same line are removed.
# Web player version archive (gh-pages) - EVERY build is kept:
#     builds/<line>.build.<N>/   ROMs, debug symbols, previews, changelog
#     versions.json              list shown at the bottom of the player page
#                                (grouped by line, older builds expandable)
#   The web player itself: main at the site root, PRs under preview/pr-P/.
# On main, missing releases of older versions listed in tools/history.txt are
# built from their commits and released as well (back-fill).
#
# Environment: GH_TOKEN, GITHUB_REPOSITORY, GITHUB_RUN_NUMBER, GAME_VERSION,
#   BUILD_SHA (commit that was built), PR_NUMBER (empty on main), PR_TITLE,
#   GBDK_HOME (for back-fill builds), DRY_RUN=1 (print only, no GitHub calls)
#
# usage: tools/ci_publish.sh [--tag-only]   (--tag-only: print the line tag)
set -euo pipefail

: "${GITHUB_REPOSITORY:?}" "${GITHUB_RUN_NUMBER:?}" "${GAME_VERSION:?}" "${BUILD_SHA:?}"
PR_NUMBER="${PR_NUMBER:-}"
PR_TITLE="${PR_TITLE:-}"
DRY_RUN="${DRY_RUN:-0}"
REPO_URL="https://github.com/${GITHUB_REPOSITORY}"
OWNER="${GITHUB_REPOSITORY%%/*}"
NAME="${GITHUB_REPOSITORY#*/}"
SITE_URL="https://${OWNER}.github.io/${NAME}"

# ------------------------------------------------------------- release line
if [ -n "$PR_NUMBER" ]; then
  LINE="pr-${PR_NUMBER}"
  KIND=pr
  TITLE="PR #${PR_NUMBER} - v${GAME_VERSION}${PR_TITLE:+ - ${PR_TITLE}} (pre-release)"
  PLAY_URL="${SITE_URL}/preview/pr-${PR_NUMBER}/"
  OLD_STYLE="^v[0-9]+\.[0-9]+\.[0-9]+-pr\.${PR_NUMBER}\.build\.[0-9]+$"
else
  LINE="v${GAME_VERSION}"
  KIND=release
  TITLE="v${GAME_VERSION}"
  PLAY_URL="${SITE_URL}/"
  # main also clears per-build releases of already merged PRs (e.g. v0.12.0-pr.3.build.26)
  OLD_STYLE="^v[0-9]+\.[0-9]+\.[0-9]+(-pr\.[0-9]+)?-build\.[0-9]+$|^v[0-9]+\.[0-9]+\.[0-9]+-pr\.[0-9]+\.build\.[0-9]+$"
fi
BUILD_ID="${LINE}.build.${GITHUB_RUN_NUMBER}"
if [ "${1:-}" = "--tag-only" ]; then
  echo "$LINE"
  exit 0
fi
echo "release line: $LINE, build: $BUILD_ID ($KIND)"

WORK="$(pwd)/_publish"
rm -rf "$WORK"
mkdir -p "$WORK/archive" "$WORK/rel"
NEW_INDEX="$WORK/new-versions.json"

gh_() {
  if [ "$DRY_RUN" = 1 ]; then echo "DRY_RUN: gh $*"; else gh "$@"; fi
}

release_exists() {
  [ "$DRY_RUN" = 1 ] && return 1
  gh release view "$1" --repo "$GITHUB_REPOSITORY" >/dev/null 2>&1
}

# --------------------------------------------- archive copy (web player)
A="$WORK/archive/$BUILD_ID"
mkdir -p "$A"
roms=()
for rom in river_raid.gb river_raid_cute.gb; do
  if [ -f "$rom" ]; then
    cp "$rom" "$A/"
    label=original
    [ "$rom" = river_raid_cute.gb ] && label=cute
    roms+=(--rom "${label}=${rom}")
  fi
done
cp -f river_raid.map river_raid.noi "$A/" 2>/dev/null || true
cp -f ci-out/assets-*.png "$A/" 2>/dev/null || true
cp CHANGELOG.md "$A/CHANGELOG.txt"
[ -f docs/DEVLOG.md ] && cp docs/DEVLOG.md "$A/DEVLOG.txt"

# ----------------------------------------------- release assets (line tag)
R="$WORK/rel"
cp river_raid.gb "$R/river_raid-${LINE}.gb"
[ -f river_raid_cute.gb ] && cp river_raid_cute.gb "$R/river_raid_cute-${LINE}.gb"
(zip -q -j "$R/river_raid-${LINE}-debug-symbols.zip" river_raid.map river_raid.noi) || true
(cd _site && zip -q -r "$R/river_raid-${LINE}-web-player.zip" .) || true
cp -f ci-out/assets-*.png "$R/" 2>/dev/null || true
cp CHANGELOG.md "$R/CHANGELOG.md"
[ -f docs/DEVLOG.md ] && cp docs/DEVLOG.md "$R/DEVLOG.md"
# build info file: which build the assets belong to
{
  echo "line:    ${LINE}"
  echo "build:   ${BUILD_ID} (CI run ${GITHUB_RUN_NUMBER})"
  echo "version: ${GAME_VERSION}"
  echo "commit:  ${BUILD_SHA}"
  echo "date:    $(date -u +'%Y-%m-%d %H:%M UTC')"
  echo "lag:     $(python3 tools/site.py lag ci-out/perf.md)"
} > "$R/BUILD-INFO.txt"

# ------------------------------------------------------ release notes
OLD_BODY="$WORK/old-body.md"
: > "$OLD_BODY"
if release_exists "$LINE"; then
  gh release view "$LINE" --repo "$GITHUB_REPOSITORY" --json body -q .body > "$OLD_BODY" || true
fi
ROW="| [${BUILD_ID}](${SITE_URL}/?build=${BUILD_ID}) | v${GAME_VERSION} | [\`${BUILD_SHA::7}\`](${REPO_URL}/commit/${BUILD_SHA}) | $(date -u +'%Y-%m-%d %H:%M') | $(python3 tools/site.py lag ci-out/perf.md) |"
SUMMARY="$(python3 tools/site.py notes CHANGELOG.md "$GAME_VERSION" --summary)"
{
  echo "**${TITLE}** - latest build \`${BUILD_ID}\`, commit [\`${BUILD_SHA::7}\`](${REPO_URL}/commit/${BUILD_SHA}), $(date -u +'%Y-%m-%d %H:%M UTC')"
  echo
  echo "This release is updated by every CI build of this line: the files below are always the newest build,"
  echo "every earlier build stays listed in the build history and playable in the web player."
  echo
  echo "- Play the newest build: ${PLAY_URL} (alternative graphics: \`?theme=cute\`)"
  echo "- All builds and versions: ${SITE_URL}/#all-versions"
  echo "- ROMs: \`river_raid-${LINE}.gb\` (original Atari-style graphics), \`river_raid_cute-${LINE}.gb\` (cute graphics)"
  echo "- History: [CHANGELOG.md](${REPO_URL}/blob/${BUILD_SHA}/CHANGELOG.md), [DEVLOG.md](${REPO_URL}/blob/${BUILD_SHA}/docs/DEVLOG.md)"
  echo
  echo "## Build history"
  echo
  python3 tools/site.py history "$OLD_BODY" "$ROW"
  echo
  if [ -f ci-out/perf.md ]; then
    echo "<details><summary>Frame timing of the newest build (PyBoy)</summary>"
    echo
    cat ci-out/perf.md
    echo
    echo "</details>"
    echo
  fi
  echo "## Changes in v${GAME_VERSION} (CHANGELOG.md)"
  echo
  python3 tools/site.py notes CHANGELOG.md "$GAME_VERSION"
  echo
} > "$WORK/notes.md"

# replace the release: the tag moves to the new commit, notes keep the history
if release_exists "$LINE"; then
  gh_ release delete "$LINE" --repo "$GITHUB_REPOSITORY" --cleanup-tag --yes
  sleep 3
fi
flags=(--target "$BUILD_SHA" --title "$TITLE" --notes-file "$WORK/notes.md")
if [ "$KIND" = pr ]; then flags+=(--prerelease --latest=false); else flags+=(--latest); fi
gh_ release create "$LINE" "$R"/* --repo "$GITHUB_REPOSITORY" "${flags[@]}"

# remove old-style per-build releases of this line (their builds stay in the web archive)
if [ "$DRY_RUN" != 1 ]; then
  mapfile -t old_tags < <(gh release list --repo "$GITHUB_REPOSITORY" --limit 300 --json tagName -q '.[].tagName' \
    | { grep -E "$OLD_STYLE" || true; })
  for old in "${old_tags[@]}"; do
    echo "removing old-style release $old"
    gh release delete "$old" --repo "$GITHUB_REPOSITORY" --cleanup-tag --yes </dev/null || true
  done
fi

python3 tools/site.py index-add "$NEW_INDEX" --id "$BUILD_ID" --line "$LINE" --version "$GAME_VERSION" \
  --kind "$KIND" --build "$GITHUB_RUN_NUMBER" ${PR_NUMBER:+--pr "$PR_NUMBER"} --sha "$BUILD_SHA" \
  --release-url "${REPO_URL}/releases/tag/${LINE}" --summary "$SUMMARY" \
  --lag "$(python3 tools/site.py lag ci-out/perf.md)" "${roms[@]}"

# --------------------------------------------------- back-fill older versions
# Every back-fill attempt is logged to gh-pages builds/_logs/ (readable without
# access to the Actions logs): backfill-<build id>.txt = one status line per attempt,
# backfill-<version>.log = full make output of a failed build.
LOGS="$WORK/archive/_logs"
bf_log() { mkdir -p "$LOGS"; echo "$(date -u +'%Y-%m-%d %H:%M') ${BUILD_ID} $*" >> "$LOGS/backfill-${BUILD_ID}.txt"; echo "back-fill: $*"; }
if [ -z "$PR_NUMBER" ] && [ -f tools/history.txt ]; then
  # read the list on fd 3: make / git / gh inside the loop must not eat its lines
  # (v0.10.0 was skipped this way on the first main build)
  while read -r -u 3 hv hsha _note; do
    [ -n "${hv:-}" ] || continue
    htag="v${hv}"
    fill_existing=0
    if release_exists "$htag"; then
      # done when the release already has a ROM; a release created by hand (no
      # files yet) gets the files of this back-fill
      if gh release view "$htag" --repo "$GITHUB_REPOSITORY" --json assets -q '.assets[].name' </dev/null \
           | grep -q '\.gb$'; then continue; fi
      fill_existing=1
    fi
    echo "back-fill: $htag from $hsha"
    wt="$WORK/wt-$hv"
    if ! git worktree add --detach "$wt" "$hsha" >/dev/null 2>&1; then
      echo "::warning::back-fill $htag: commit $hsha not found"; bf_log "$htag FAILED: commit $hsha not found"; continue
    fi
    ha="$WORK/archive/$htag"
    hr="$WORK/rel-$hv"
    mkdir -p "$ha" "$hr"
    hroms=()
    if make -C "$wt" GBDK_HOME="${GBDK_HOME:-/opt/gbdk}" </dev/null >"$WORK/build-$hv.log" 2>&1; then
      cp "$wt/river_raid.gb" "$ha/"
      cp "$wt/river_raid.gb" "$hr/river_raid-${htag}.gb"
      label=original
      [ -d "$wt/art/cute" ] || label=default
      hroms+=(--rom "${label}=river_raid.gb")
      (zip -q -j "$hr/river_raid-${htag}-debug-symbols.zip" "$wt/river_raid.map" "$wt/river_raid.noi") || true
    else
      echo "::warning::back-fill $htag: build failed"; tail -n 20 "$WORK/build-$hv.log"
      mkdir -p "$LOGS"; cp "$WORK/build-$hv.log" "$LOGS/backfill-${hv}.log"
      bf_log "$htag FAILED: build failed (see backfill-${hv}.log)"; continue
    fi
    if [ -d "$wt/art/cute" ] && make -C "$wt" GBDK_HOME="${GBDK_HOME:-/opt/gbdk}" THEME=cute >>"$WORK/build-$hv.log" 2>&1; then
      cp "$wt/river_raid_cute.gb" "$ha/"
      cp "$wt/river_raid_cute.gb" "$hr/river_raid_cute-${htag}.gb"
      hroms+=(--rom "cute=river_raid_cute.gb")
    fi
    cp "$wt/CHANGELOG.md" "$ha/CHANGELOG.txt"
    cp "$wt/CHANGELOG.md" "$hr/CHANGELOG.md"
    hdate="$(git show -s --format=%cI "$hsha")"
    hsum="$(python3 tools/site.py notes "$wt/CHANGELOG.md" "$hv" --summary)"
    {
      echo "**v${hv}** - commit [\`${hsha::7}\`](${REPO_URL}/commit/${hsha}) (${hdate}), released later from the project history (${_note:-})."
      echo
      echo "- Play this version: ${SITE_URL}/?build=${htag}"
      echo
      echo "## Changes in v${hv} (CHANGELOG.md)"
      echo
      python3 tools/site.py notes "$wt/CHANGELOG.md" "$hv"
    } > "$WORK/notes-$hv.md"
    # GitHub refuses to let the CI token create a tag on some old commits
    # (403 "Resource not accessible by integration": the commit's workflow
    # file differs and GITHUB_TOKEN has no `workflows` permission). Then the
    # version is still archived in the web player, and the release is filled
    # in as soon as a release with that tag exists (created once by hand on
    # github.com, see CHANGELOG 0.12.4).
    rel_log="$WORK/release-$hv.log"
    hrel_url="${REPO_URL}/releases/tag/${htag}"
    if [ "$fill_existing" = 1 ]; then
      if gh_ release upload "$htag" "$hr"/* --repo "$GITHUB_REPOSITORY" --clobber </dev/null >"$rel_log" 2>&1 \
         && gh_ release edit "$htag" --repo "$GITHUB_REPOSITORY" --title "v${hv}" --notes-file "$WORK/notes-$hv.md" \
              --draft=false --latest=false </dev/null >>"$rel_log" 2>&1; then
        bf_log "$htag assets added to the existing release"
      else
        mkdir -p "$LOGS"; cp "$rel_log" "$LOGS/backfill-${hv}-release.log"
        bf_log "$htag FAILED: upload to the existing release (see backfill-${hv}-release.log)"
        hrel_url="${REPO_URL}/commit/${hsha}"
      fi
    elif gh_ release create "$htag" "$hr"/* --repo "$GITHUB_REPOSITORY" --target "$hsha" --title "v${hv}" \
         --notes-file "$WORK/notes-$hv.md" --latest=false </dev/null >"$rel_log" 2>&1; then
      bf_log "$htag released from ${hsha::7}"
    else
      mkdir -p "$LOGS"; cp "$rel_log" "$LOGS/backfill-${hv}-release.log"
      echo "::warning::release $htag failed (archived in the web player only)"; tail -n 5 "$rel_log"
      bf_log "$htag NO RELEASE: GitHub refused to create the tag (see backfill-${hv}-release.log); archived in the web player; create release ${htag} at ${hsha::7} once on github.com and the next main build adds the files"
      hrel_url="${REPO_URL}/commit/${hsha}"
    fi
    python3 tools/site.py index-add "$NEW_INDEX" --id "$htag" --line "$htag" --version "$hv" --kind history \
      --sha "$hsha" --date "$hdate" --release-url "$hrel_url" \
      --summary "$hsum" "${hroms[@]}"
    git worktree remove --force "$wt" || true
  done 3< <(grep -v '^\s*#' tools/history.txt || true)
fi

# ------------------------------------------------------------------ gh-pages
publish_pages() {
  local remote="https://x-access-token:${GH_TOKEN}@github.com/${GITHUB_REPOSITORY}.git"
  rm -rf "$WORK/pages"
  if git ls-remote --exit-code --heads "$remote" gh-pages >/dev/null 2>&1; then
    git clone --quiet --depth 1 --branch gh-pages "$remote" "$WORK/pages"
  else
    mkdir -p "$WORK/pages"
    git -C "$WORK/pages" init -q -b gh-pages
    git -C "$WORK/pages" remote add origin "$remote"
  fi
  local P="$WORK/pages"
  if [ -n "$PR_NUMBER" ]; then
    rm -rf "$P/preview/pr-${PR_NUMBER}"
    mkdir -p "$P/preview/pr-${PR_NUMBER}"
    cp -r _site/. "$P/preview/pr-${PR_NUMBER}/"
  else
    find "$P" -mindepth 1 -maxdepth 1 ! -name .git ! -name preview ! -name builds ! -name versions.json \
      -exec rm -rf {} +
    cp -r _site/. "$P/"
  fi
  mkdir -p "$P/builds"
  cp -r "$WORK/archive/." "$P/builds/"
  python3 tools/site.py index-merge "$P/versions.json" "$NEW_INDEX"
  touch "$P/.nojekyll"
  git -C "$P" config user.name "github-actions[bot]"
  git -C "$P" config user.email "41898283+github-actions[bot]@users.noreply.github.com"
  git -C "$P" add -A
  if git -C "$P" diff --cached --quiet; then
    echo "gh-pages: nothing to publish"
    return 0
  fi
  git -C "$P" commit -q -m "Publish ${BUILD_ID} (${BUILD_SHA::7})"
  git -C "$P" push -q origin gh-pages
}

if [ "$DRY_RUN" = 1 ]; then
  echo "DRY_RUN: skip gh-pages"; cat "$WORK/notes.md"; cat "$NEW_INDEX"; exit 0
fi
# another run may push gh-pages at the same time: start again from a fresh clone
for attempt in 1 2 3 4; do
  if publish_pages; then exit 0; fi
  echo "gh-pages push failed (attempt $attempt), retrying"
  sleep $((attempt * 5))
done
echo "::error::could not publish gh-pages"
exit 1

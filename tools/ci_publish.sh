#!/usr/bin/env bash
# CI publishing: GitHub releases + web player version archive on gh-pages.
#
# Called by .github/workflows/build.yml after the ROMs, previews and the web
# player (_site/) were built. Every CI build becomes:
#   - a GitHub release with the ROMs and everything else we have
#       push to main : vX.Y.Z             (first build of a version, "latest")
#                      vX.Y.Z-build.N     (later builds of the same version)
#       pull request : vX.Y.Z-pr.P.build.N (pre-release)
#   - an entry in the version archive of the web player
#       gh-pages/builds/<tag>/   ROMs, debug symbols, previews, changelog
#       gh-pages/versions.json   list shown at the bottom of the player page
#   - the web player itself: main at the site root, PRs under preview/pr-P/
# On main, missing releases of older versions listed in tools/history.txt are
# built from their commits and released as well (back-fill).
#
# Environment: GH_TOKEN, GITHUB_REPOSITORY, GITHUB_RUN_NUMBER, GAME_VERSION,
#   BUILD_SHA (commit that was built), PR_NUMBER (empty on main),
#   GBDK_HOME (for back-fill builds), DRY_RUN=1 (print only, no GitHub calls)
set -euo pipefail

: "${GITHUB_REPOSITORY:?}" "${GITHUB_RUN_NUMBER:?}" "${GAME_VERSION:?}" "${BUILD_SHA:?}"
PR_NUMBER="${PR_NUMBER:-}"
DRY_RUN="${DRY_RUN:-0}"
REPO_URL="https://github.com/${GITHUB_REPOSITORY}"
OWNER="${GITHUB_REPOSITORY%%/*}"
NAME="${GITHUB_REPOSITORY#*/}"
SITE_URL="https://${OWNER}.github.io/${NAME}"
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

# ---------------------------------------------------------------- this build
if [ -n "$PR_NUMBER" ]; then
  TAG="v${GAME_VERSION}-pr.${PR_NUMBER}.build.${GITHUB_RUN_NUMBER}"
  TITLE="v${GAME_VERSION} - PR #${PR_NUMBER} build ${GITHUB_RUN_NUMBER} (pre-release)"
  KIND=pr
  PLAY_URL="${SITE_URL}/preview/pr-${PR_NUMBER}/"
elif release_exists "v${GAME_VERSION}"; then
  TAG="v${GAME_VERSION}-build.${GITHUB_RUN_NUMBER}"
  TITLE="v${GAME_VERSION} build ${GITHUB_RUN_NUMBER}"
  KIND=release
  PLAY_URL="${SITE_URL}/"
else
  TAG="v${GAME_VERSION}"
  TITLE="v${GAME_VERSION}"
  KIND=release
  PLAY_URL="${SITE_URL}/"
fi
if [ -n "${RELEASE_TAG:-}" ] && [ "${1:-}" != "--tag-only" ]; then
  TAG="$RELEASE_TAG"  # decided by the earlier --tag-only step of this run
fi
if [ "${1:-}" = "--tag-only" ]; then
  # used before the web player is assembled (index.html shows its build tag)
  echo "$TAG"
  exit 0
fi
echo "tag: $TAG ($KIND)"

# archive copy for the web player (original file names, played by ?build=)
A="$WORK/archive/$TAG"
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

# release assets (tagged file names)
R="$WORK/rel"
cp river_raid.gb "$R/river_raid-${TAG}.gb"
[ -f river_raid_cute.gb ] && cp river_raid_cute.gb "$R/river_raid_cute-${TAG}.gb"
(zip -q -j "$R/river_raid-${TAG}-debug-symbols.zip" river_raid.map river_raid.noi) || true
(cd _site && zip -q -r "$R/river_raid-${TAG}-web-player.zip" .) || true
cp -f ci-out/assets-*.png "$R/" 2>/dev/null || true
cp CHANGELOG.md "$R/CHANGELOG.md"
[ -f docs/DEVLOG.md ] && cp docs/DEVLOG.md "$R/DEVLOG.md"

SUMMARY="$(python3 tools/site.py notes CHANGELOG.md "$GAME_VERSION" --summary)"
{
  echo "**${TITLE}** - commit [\`${BUILD_SHA::7}\`](${REPO_URL}/commit/${BUILD_SHA}), CI build ${GITHUB_RUN_NUMBER}, $(date -u +'%Y-%m-%d %H:%M UTC')"
  echo
  echo "- Play in the browser: ${PLAY_URL} (alternative graphics: \`?theme=cute\`)"
  echo "- Play exactly this build: ${SITE_URL}/?build=${TAG}"
  echo "- ROMs: \`river_raid-${TAG}.gb\` (original Atari-style graphics), \`river_raid_cute-${TAG}.gb\` (cute graphics)"
  echo "- Full history: [CHANGELOG.md](${REPO_URL}/blob/${BUILD_SHA}/CHANGELOG.md), [DEVLOG.md](${REPO_URL}/blob/${BUILD_SHA}/docs/DEVLOG.md)"
  echo
  if [ -f ci-out/perf.md ]; then
    echo "<details><summary>Frame timing (PyBoy)</summary>"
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

flags=(--target "$BUILD_SHA" --title "$TITLE" --notes-file "$WORK/notes.md" --generate-notes)
if [ "$KIND" = pr ]; then flags+=(--prerelease --latest=false); else flags+=(--latest); fi
if release_exists "$TAG"; then
  # re-run of the same CI build: refresh the assets
  gh_ release upload "$TAG" "$R"/* --repo "$GITHUB_REPOSITORY" --clobber
else
  gh_ release create "$TAG" "$R"/* --repo "$GITHUB_REPOSITORY" "${flags[@]}"
fi

python3 tools/site.py index-add "$NEW_INDEX" --id "$TAG" --version "$GAME_VERSION" --kind "$KIND" \
  --build "$GITHUB_RUN_NUMBER" ${PR_NUMBER:+--pr "$PR_NUMBER"} --sha "$BUILD_SHA" \
  --release-url "${REPO_URL}/releases/tag/${TAG}" --summary "$SUMMARY" "${roms[@]}"

# --------------------------------------------------- back-fill older versions
if [ -z "$PR_NUMBER" ] && [ -f tools/history.txt ]; then
  { grep -v '^\s*#' tools/history.txt || true; } | while read -r hv hsha _note; do
    [ -n "${hv:-}" ] || continue
    htag="v${hv}"
    if release_exists "$htag"; then continue; fi
    echo "back-fill: $htag from $hsha"
    wt="$WORK/wt-$hv"
    if ! git worktree add --detach "$wt" "$hsha" >/dev/null 2>&1; then
      echo "::warning::back-fill $htag: commit $hsha not found"; continue
    fi
    ha="$WORK/archive/$htag"
    hr="$WORK/rel-$hv"
    mkdir -p "$ha" "$hr"
    hroms=()
    if make -C "$wt" GBDK_HOME="${GBDK_HOME:-/opt/gbdk}" >"$WORK/build-$hv.log" 2>&1; then
      cp "$wt/river_raid.gb" "$ha/"
      cp "$wt/river_raid.gb" "$hr/river_raid-${htag}.gb"
      label=original
      [ -d "$wt/art/cute" ] || label=default
      hroms+=(--rom "${label}=river_raid.gb")
      (zip -q -j "$hr/river_raid-${htag}-debug-symbols.zip" "$wt/river_raid.map" "$wt/river_raid.noi") || true
    else
      echo "::warning::back-fill $htag: build failed"; tail -n 20 "$WORK/build-$hv.log"; continue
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
      echo "- Play exactly this version: ${SITE_URL}/?build=${htag}"
      echo
      echo "## Changes in v${hv} (CHANGELOG.md)"
      echo
      python3 tools/site.py notes "$wt/CHANGELOG.md" "$hv"
    } > "$WORK/notes-$hv.md"
    gh_ release create "$htag" "$hr"/* --repo "$GITHUB_REPOSITORY" --target "$hsha" --title "v${hv}" \
      --notes-file "$WORK/notes-$hv.md" --latest=false || { echo "::warning::release $htag failed"; continue; }
    python3 tools/site.py index-add "$NEW_INDEX" --id "$htag" --version "$hv" --kind history \
      --sha "$hsha" --date "$hdate" --release-url "${REPO_URL}/releases/tag/${htag}" \
      --summary "$hsum" "${hroms[@]}"
    git worktree remove --force "$wt" || true
  done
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
  git -C "$P" commit -q -m "Publish ${TAG} (${BUILD_SHA::7})"
  git -C "$P" push -q origin gh-pages
}

if [ "$DRY_RUN" = 1 ]; then
  echo "DRY_RUN: skip gh-pages"; cat "$NEW_INDEX"; exit 0
fi
# another run may push gh-pages at the same time: start again from a fresh clone
for attempt in 1 2 3 4; do
  if publish_pages; then exit 0; fi
  echo "gh-pages push failed (attempt $attempt), retrying"
  sleep $((attempt * 5))
done
echo "::error::could not publish gh-pages"
exit 1

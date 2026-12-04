#!/usr/bin/env python3
"""Helpers for the CI web player, the version archive and GitHub releases.

usage:
  python3 tools/site.py patch-binjgb SIMPLE_JS
      Patch binjgb's simple.js: the ROM comes from the ?rom= query parameter
      (default river_raid.gb) and is always downloaded fresh (no browser cache).

  python3 tools/site.py notes CHANGELOG VERSION [--summary]
      Print the CHANGELOG.md section of VERSION (release notes), or only its
      first paragraph with --summary.

  python3 tools/site.py index-add VERSIONS_JSON --id ID --version X.Y.Z
      --kind release|pr|history [--build N] [--pr N] [--sha SHA] [--date ISO]
      [--release-url URL] [--summary TEXT] --rom LABEL=FILE [--rom ...]
      Add (or replace) one build in the version archive list that the web
      player shows at the bottom of the page. ROM files are relative to
      builds/ID/ on the Pages site. Newest entries first.

  python3 tools/site.py index-merge VERSIONS_JSON NEW_JSON
      Add every build of NEW_JSON (written by index-add) to VERSIONS_JSON.

  python3 tools/site.py lag PERF_MD
      Print the lag frames of a profile as "DMG 0 / CGB 0" ("n/a" if missing).

  python3 tools/site.py history OLD_RELEASE_BODY NEW_ROW
      Print the "Build history" table of a release: NEW_ROW on top, then the
      rows of the previous release body (between the history markers).
"""
import argparse
import datetime
import json
import os
import re
import sys

# --------------------------------------------------------------- binjgb
ROM_LINE = re.compile(r"^const ROM_FILENAME = .*$", re.M)
ROM_LINE_NEW = ("const ROM_FILENAME = new URLSearchParams(window.location.search).get('rom') || "
                "'river_raid.gb';")
FETCH_OLD = "let response = await fetch(ROM_FILENAME);"
FETCH_NEW = ("let response = await fetch(ROM_FILENAME + (ROM_FILENAME.indexOf('?') < 0 ? '?' : '&') + "
             "'nocache=' + Date.now(), {cache: 'no-store'});")


def patch_binjgb(path):
    src = open(path, encoding="utf-8").read()
    if len(ROM_LINE.findall(src)) != 1 or src.count(FETCH_OLD) != 1:
        raise SystemExit("%s: unexpected binjgb simple.js layout - update tools/site.py" % path)
    src = ROM_LINE.sub(lambda m: ROM_LINE_NEW, src)
    src = src.replace(FETCH_OLD, FETCH_NEW)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(src)
    print("patched %s (ROM from ?rom=, fetched with cache: no-store)" % path)


# ------------------------------------------------------------ changelog
def changelog_section(path, version):
    text = open(path, encoding="utf-8").read()
    m = re.search(r"^## \[%s\][^\n]*\n(.*?)(?=^## \[|\Z)" % re.escape(version), text, re.M | re.S)
    return m.group(1).strip() if m else ""


def summary_of(section):
    for para in re.split(r"\n\s*\n", section):
        para = para.strip()
        if para and not para.startswith("#"):
            return " ".join(para.split())
    return ""


# ------------------------------------------------------ release history
HIST_START = "<!-- build-history:start -->"
HIST_END = "<!-- build-history:end -->"
HIST_HEAD = "| Build | Version | Commit | Date (UTC) | Lag frames |\n|---|---|---|---|---|"


def lag_of(path):
    if not os.path.exists(path):
        return "n/a"
    out = []
    for line in open(path, encoding="utf-8"):
        m = re.match(r"^\|\s*(DMG|CGB)\s*\|\s*\d+\s*\|\s*(\d+)\s*\|", line)
        if m:
            out.append("%s %s" % (m.group(1), m.group(2)))
    return " / ".join(out) if out else "n/a"


def history(old_body_path, new_row):
    rows = []
    if os.path.exists(old_body_path):
        body = open(old_body_path, encoding="utf-8").read()
        if HIST_START in body and HIST_END in body:
            block = body.split(HIST_START, 1)[1].split(HIST_END, 1)[0]
            rows = [l.strip() for l in block.splitlines()
                    if l.strip().startswith("| [") and l.strip() != new_row.strip()]
    return "\n".join([HIST_START, HIST_HEAD, new_row.strip()] + rows + [HIST_END])


# ---------------------------------------------------------- version index
def load_index(path):
    if not os.path.exists(path):
        return []
    with open(path, encoding="utf-8") as f:
        entries = json.load(f).get("builds", [])
    for e in entries:
        normalize_legacy(e)
    return entries


def normalize_legacy(e):
    """Entries written before release lines (v0.12.0 build 26/27) have no
    "line": map old per-build tags to their line and point the release link
    at the line release (old per-build releases are deleted)."""
    if e.get("line"):
        return
    eid = e.get("id") or ""
    m = re.match(r"^v\d+\.\d+\.\d+-pr\.(\d+)\.build\.\d+$", eid)
    if m:
        e["line"] = "pr-" + m.group(1)
    else:
        m = re.match(r"^(v\d+\.\d+\.\d+)(-build\.\d+)?$", eid)
        e["line"] = m.group(1) if m else eid
    url = e.get("release_url") or ""
    if "/releases/tag/" in url:
        base = url.split("/releases/tag/")[0]
        if m and e["line"].startswith("pr-"):
            # PR merged before line releases existed: link the pull request
            e["release_url"] = base + "/pull/" + e["line"][3:]
        else:
            e["release_url"] = base + "/releases/tag/" + e["line"]


def save_index(path, entries, new_entries):
    ids = {e["id"] for e in new_entries}
    entries = [e for e in entries if e.get("id") not in ids] + list(new_entries)
    entries.sort(key=lambda e: e.get("date") or "", reverse=True)
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"builds": entries}, f, indent=1)
        f.write("\n")
    print("%s: %d builds (added %s)" % (path, len(entries), ", ".join(sorted(ids))))


def index_add(args):
    roms = []
    for r in args.rom or []:
        label, _, fname = r.partition("=")
        if not fname:
            raise SystemExit("--rom must be LABEL=FILE, got %r" % r)
        roms.append({"label": label, "file": fname})
    entry = {
        "id": args.id,
        "line": args.line or args.id,
        "version": args.version,
        "lag": args.lag,
        "kind": args.kind,
        "build": args.build,
        "pr": args.pr,
        "sha": args.sha,
        "date": args.date or datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "release_url": args.release_url,
        "summary": args.summary,
        "roms": roms,
    }
    save_index(args.file, load_index(args.file), [entry])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("patch-binjgb")
    p.add_argument("simple_js")
    p = sub.add_parser("notes")
    p.add_argument("changelog")
    p.add_argument("version")
    p.add_argument("--summary", action="store_true")
    p = sub.add_parser("index-add")
    p.add_argument("file")
    p.add_argument("--id", required=True)
    p.add_argument("--line", help="release line (GitHub release tag) the build belongs to")
    p.add_argument("--lag", help="lag frames text, e.g. 'DMG 0 / CGB 0'")
    p.add_argument("--version", required=True)
    p.add_argument("--kind", required=True, choices=["release", "pr", "history"])
    p.add_argument("--build", type=int)
    p.add_argument("--pr", type=int)
    p.add_argument("--sha")
    p.add_argument("--date")
    p.add_argument("--release-url")
    p.add_argument("--summary")
    p.add_argument("--rom", action="append")
    p = sub.add_parser("index-merge")
    p.add_argument("file")
    p.add_argument("new")
    p = sub.add_parser("lag")
    p.add_argument("perf_md")
    p = sub.add_parser("history")
    p.add_argument("old_body")
    p.add_argument("row")
    args = ap.parse_args()

    if args.cmd == "patch-binjgb":
        patch_binjgb(args.simple_js)
    elif args.cmd == "notes":
        sec = changelog_section(args.changelog, args.version)
        print(summary_of(sec) if args.summary else sec)
    elif args.cmd == "lag":
        print(lag_of(args.perf_md))
    elif args.cmd == "history":
        print(history(args.old_body, args.row))
    elif args.cmd == "index-merge":
        save_index(args.file, load_index(args.file), load_index(args.new))
    else:
        index_add(args)
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Check that the version number is consistent everywhere.

The single source of truth is the VERSION file (MAJOR.MINOR.PATCH, see the
"Versioning" section of CHANGELOG.md). It must match src/version.h and the
newest release heading in CHANGELOG.md, and docs/DEVLOG.md must have an
entry ("## ... vX.Y.Z ...") for it.

usage: python3 tools/check_version.py
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8") as f:
        return f.read()


def main():
    errors = []
    version = read("VERSION").strip()
    m = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)", version)
    if not m:
        print("VERSION must be MAJOR.MINOR.PATCH, got %r" % version)
        return 1
    major, minor, patch = (int(x) for x in m.groups())

    hdr = read("src/version.h")
    defs = dict(re.findall(r"#define\s+(GAME_VERSION_\w+)\s+(\S+)", hdr))
    want = {
        "GAME_VERSION_MAJOR": str(major),
        "GAME_VERSION_MINOR": str(minor),
        "GAME_VERSION_PATCH": str(patch),
        "GAME_VERSION_STRING": '"%s"' % version,
    }
    for k, v in want.items():
        if defs.get(k) != v:
            errors.append("src/version.h: %s is %s, expected %s" % (k, defs.get(k), v))

    releases = re.findall(r"^## \[(\d+\.\d+\.\d+)\]", read("CHANGELOG.md"), re.M)
    if not releases:
        errors.append("CHANGELOG.md: no '## [x.y.z]' release heading")
    elif releases[0] != version:
        errors.append("CHANGELOG.md: newest release is %s, VERSION is %s" % (releases[0], version))

    devlog = os.path.join(ROOT, "docs", "DEVLOG.md")
    if not os.path.exists(devlog):
        errors.append("docs/DEVLOG.md is missing")
    elif not re.search(r"^## .*\bv%s\b" % re.escape(version), read("docs/DEVLOG.md"), re.M):
        errors.append("docs/DEVLOG.md: no '## ... v%s ...' entry for the current version" % version)

    if errors:
        print("\n".join(errors))
        return 1
    print("version %s consistent (VERSION, src/version.h, CHANGELOG.md, docs/DEVLOG.md)" % version)
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Resolve the next release tag and compose the draft release notes.

Used by .github/workflows/release-draft.yml. Prints ``tag=ReleaseX.Y.Z`` on
stdout (GITHUB_OUTPUT format) and writes the notes file: the standing template
with the ``## Changes:`` list pre-filled from commit subjects, to be rewritten
by hand before publishing.

Usage:
    python tools/ci/release/prepare-release-draft.py --notes out.md [--version 3.5.4]
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

TEMPLATE = Path(__file__).with_name("release-notes-template.md")
PLACEHOLDER = "{{CHANGES}}"
TAG_PREFIX = "Release"

# Only commits touching these paths can change what a player downloads.
SHIPPED_PATHS = ("src", "res", "cmake", "CMakeLists.txt", "vcpkg.json")

Version = tuple[int, int, int]


def parse_version(text: str) -> Version | None:
    match = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)", text)
    return tuple(int(part) for part in match.groups()) if match else None


def next_version(previous: Version) -> Version:
    """Each component is one digit by convention: 3.4.9 is followed by 3.5.0."""
    major, minor, patch = previous
    patch += 1
    if patch > 9:
        minor, patch = minor + 1, 0
    if minor > 9:
        major, minor = major + 1, 0
    return major, minor, patch


def git(*args: str) -> str:
    return subprocess.run(
        ["git", *args], check=True, capture_output=True, text=True, encoding="utf-8"
    ).stdout


def released_versions() -> list[Version]:
    found = []
    for tag in git("tag", "--list", f"{TAG_PREFIX}*").split():
        version = parse_version(tag.removeprefix(TAG_PREFIX))
        if version:
            found.append(version)
    return sorted(found)


def tag_name(version: Version) -> str:
    return TAG_PREFIX + ".".join(str(part) for part in version)


def changes_since(previous: Version | None) -> str:
    if previous is None:
        return "- "
    subjects = git(
        "log", "--no-merges", "--reverse", "--format=%s",
        f"refs/tags/{tag_name(previous)}..HEAD", "--", *SHIPPED_PATHS,
    ).splitlines()
    return "\n".join(f"- {subject}" for subject in subjects) or "- "


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", default="", help="X.Y.Z; empty picks the next one.")
    parser.add_argument("--notes", type=Path, required=True)
    args = parser.parse_args()

    released = released_versions()
    requested = args.version.strip().removeprefix(TAG_PREFIX)
    if requested:
        version = parse_version(requested)
        if version is None:
            print(f"ERROR: version must look like 3.5.4, got {args.version!r}", file=sys.stderr)
            return 1
    elif released:
        version = next_version(released[-1])
    else:
        print(f"ERROR: no {TAG_PREFIX}X.Y.Z tag found; pass --version", file=sys.stderr)
        return 1

    previous = max((v for v in released if v < version), default=None)
    template = TEMPLATE.read_text(encoding="utf-8")
    if PLACEHOLDER not in template:
        print(f"ERROR: {TEMPLATE.name} has no {PLACEHOLDER}", file=sys.stderr)
        return 1
    args.notes.write_text(
        template.replace(PLACEHOLDER, changes_since(previous)),
        encoding="utf-8",
        newline="\n",
    )

    print(f"tag={tag_name(version)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

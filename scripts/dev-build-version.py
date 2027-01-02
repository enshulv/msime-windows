#!/usr/bin/env python3
"""Derive the dev-build and nightly version from the latest release.

The base is the higher of two versions: the highest release tag (vMAJOR.MINOR.PATCH, no suffix) in
the history of HEAD, and version.txt. Releases are tagged on develop without writing version.txt
back, so the tags are what say which version is current. The dev number keeps that base for human
recognition and appends a date and the short commit: 0.16.2-dev.20261019.7fa6fb1a.

The tags need a full clone. On GitHub Actions a shallow clone, or a history without any release
tag, fails the build; locally it falls back to what is at hand and says so on stderr.

The strings go to the installer name and the settings page. The TSF DLL's VERSIONINFO quad has
four 16-bit fields, so the date compresses to YYMMDD in the fourth slot: 0.16.2.261019. yy > 79
sorts above every year this product exists, and any real release leaves that slot at 0, so a dev
DLL always reads as newer than its own base and older than the next release. The settings page's
parseVersion strips the -dev suffix and compares 0.16.2, which is why the update check stays quiet.

Windows filenames and Inno Setup accept the dots in the short hash; a detached HEAD (workflow
dispatch on a raw SHA) falls back to the first twelve hex digits.

    python scripts/dev-build-version.py                  # display version and date, one per line
    python scripts/dev-build-version.py --display        # 0.16.2-dev.20261019.7fa6fb1a
    python scripts/dev-build-version.py --base           # 0.16.2
    python scripts/dev-build-version.py --date           # 261019
    python scripts/dev-build-version.py --github-output "$GITHUB_OUTPUT"  # all of them as step outputs
"""

from __future__ import annotations

import argparse
import datetime
import os
import re
import subprocess
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
VERSION_FILE = REPO_ROOT / "version.txt"

SEMVER = re.compile(r"^(\d+)\.(\d+)\.(\d+)$")
RELEASE_TAG = re.compile(r"^v(\d+)\.(\d+)\.(\d+)$")
SHORT_SHA = re.compile(r"^[0-9a-f]{7,40}$")


Version = tuple[int, int, int]


def git(*args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(["git", *args], cwd=REPO_ROOT, capture_output=True, text=True)


def read_version_file() -> Version:
    if not VERSION_FILE.is_file():
        raise SystemExit(f"error: {VERSION_FILE} is missing")
    raw = VERSION_FILE.read_text(encoding="utf-8").strip()
    match = SEMVER.match(raw)
    if not match:
        raise SystemExit(f"error: version.txt must hold MAJOR.MINOR.PATCH, got {raw!r}")
    return tuple(map(int, match.groups()))


def read_released_versions() -> list[Version]:
    matches = map(RELEASE_TAG.match, git("tag", "--merged", "HEAD", "--list", "v*").stdout.splitlines())
    return [tuple(map(int, match.groups())) for match in matches if match]


def read_base() -> str:
    released = read_released_versions()
    base = ".".join(map(str, max([read_version_file(), *released])))
    if git("rev-parse", "--is-shallow-repository").stdout.strip() == "true":
        problem = "the clone is shallow, so a release tag can be out of reach"
    elif not released:
        problem = "there is no release tag (vMAJOR.MINOR.PATCH) in the history of HEAD"
    else:
        return base
    if os.environ.get("GITHUB_ACTIONS") == "true":
        raise SystemExit(
            f"error: cannot derive the base version: {problem}. Check out with fetch-depth: 0 "
            "(filter: blob:none keeps it small) and make sure the repository has the release tags."
        )
    print(f"note: {problem}; using {base} from version.txt and the tags at hand", file=sys.stderr)
    return base


def read_short_sha(explicit: str | None) -> str:
    if explicit:
        sha = explicit.strip().lower()
        if not SHORT_SHA.match(sha):
            raise SystemExit(f"error: --commit must be hex digits, got {explicit!r}")
        return sha[:12]
    result = subprocess.run(
        ["git", "rev-parse", "--short=12", "HEAD"],
        cwd=REPO_ROOT,
        capture_output=True,
        text=True,
    )
    if result.returncode != 0:
        raise SystemExit(f"error: cannot read the commit: {result.stderr.strip()}")
    return result.stdout.strip()


def build(base: str, today: datetime.date, sha: str, channel: str = "dev") -> dict[str, str]:
    # 四段 quad 的末位放 YYMMDD：YY > 79 恒大于本产品存在的一切年份，任何正式版该位是 0，
    # 所以 dev DLL 恒读作比基线新、比下一个发布旧。
    date = today.strftime("%y%m%d")
    return {
        "base": base,
        "date": date,
        "quad": f"{base}.{date}",
        "display": f"{base}-{channel}.{today:%Y%m%d}.{sha}",
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    output = parser.add_mutually_exclusive_group()
    output.add_argument("--display", action="store_true", help="print the display version only")
    output.add_argument("--base", action="store_true", help="print the base version only")
    output.add_argument("--date", action="store_true", help="print the YYMMDD stamp only")
    output.add_argument("--github-output", metavar="PATH", help="append base, date, quad and display to this file")
    parser.add_argument("--commit", metavar="SHA", help="use this short commit instead of reading git")
    parser.add_argument(
        "--channel",
        default="dev",
        help="prerelease label in the display version: dev for feature builds, nightly for the scheduled one",
    )
    args = parser.parse_args()

    version = build(read_base(), datetime.date.today(), read_short_sha(args.commit), args.channel)
    if args.github_output:
        with open(args.github_output, "a", encoding="utf-8") as stream:
            stream.writelines(f"{name}={value}\n" for name, value in version.items())
    elif args.display:
        print(version["display"])
    elif args.base:
        print(version["base"])
    elif args.date:
        print(version["date"])
    else:
        print(version["display"])
        print(version["date"])
    return 0


if __name__ == "__main__":
    sys.exit(main())

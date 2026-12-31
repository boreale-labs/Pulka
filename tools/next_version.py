#!/usr/bin/env python3
# Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
"""The release a development build leads to, printed as X.Y.Z.

CMakeLists.txt holds the last release's version (release-please bumps it when
its pull request merges), so a build of main or of a pull request, made after
that release, would show a version that is already out. This prints the
release that comes next: the one the open release pull request proposes
("chore(main): release 1.4.0"; on that pull request's own branch CMakeLists.txt already holds it), else the next patch. CI hands it to the build
as PULKA_NEXT_VERSION (display only: app::display_version()).

    tools/next_version.py [CMakeLists.txt]     # GITHUB_REPOSITORY, GITHUB_TOKEN

Never fails: with no network or no token the next patch is printed.
"""
import json
import os
import re
import sys
import urllib.request

RELEASE_BRANCH = "release-please--branches--main"   # release-please appends --components--<name>


def current_version(cmake_text):
    parts = re.findall(r'^set\(VERSION_(?:MAJOR|MINOR|ALTER) "(\d+)"\)', cmake_text, re.M)
    if len(parts) != 3:
        raise ValueError("VERSION_MAJOR/MINOR/ALTER not found")
    return tuple(int(p) for p in parts)


def proposed_version(title):
    m = re.search(r"\brelease (\d+)\.(\d+)\.(\d+)\b", title or "")
    return tuple(int(p) for p in m.groups()) if m else None


def next_version(current, proposed):
    """The proposed release if it is not older than the current one, else the next patch.

    Equal counts: a build of the release pull request itself already carries the
    proposed version in CMakeLists.txt (release-please bumps it on that branch)."""
    if proposed and proposed >= current:
        return proposed
    return (current[0], current[1], current[2] + 1)


def release_pr_title(repo, token):
    url = f"https://api.github.com/repos/{repo}/pulls?state=open&base=main&per_page=100"
    req = urllib.request.Request(url, headers={"Accept": "application/vnd.github+json"})
    if token:
        req.add_header("Authorization", f"Bearer {token}")
    with urllib.request.urlopen(req, timeout=20) as resp:
        prs = json.load(resp)
    for pr in prs:
        if pr["head"]["ref"].startswith(RELEASE_BRANCH) and (pr["head"].get("repo") or {}).get("full_name") == repo:
            return pr["title"]
    return ""


def main(argv):
    with open(argv[1] if len(argv) > 1 else "CMakeLists.txt") as f:
        current = current_version(f.read())
    proposed = None
    repo = os.environ.get("GITHUB_REPOSITORY", "")
    if repo:
        try:
            proposed = proposed_version(release_pr_title(repo, os.environ.get("GITHUB_TOKEN", "")))
        except Exception as e:  # network, rate limit, bad JSON: the patch will do
            print(f"next_version: {e}", file=sys.stderr)
    print("{}.{}.{}".format(*next_version(current, proposed)))


if __name__ == "__main__":
    main(sys.argv)

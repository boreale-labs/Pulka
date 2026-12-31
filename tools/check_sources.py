#!/usr/bin/env python3
"""Static checks on the layout of source/ (run in CI and by `make check`).

Errors:
- the kit (source/kit) including the app: a file of the kit includes only
  the kit, the standard library, Aurore, boreale-link and the vendored
  libraries, plus the app's identity and settings (APP_CONTRACT below); it
  asks the app's
  screens through ui::app_hooks (ui/app_hooks.hpp) or Aurore's ui::hooks. The kit is what Pulka shares
  with PlayGuard: it must stay ready to become a library of its own;
- an include going up the layers: ui/, view/ and util/ (the kit's and the
  app's) never include activity/ or tab/; a flow of action/ includes only
  the screens it opens itself, listed below with why;
- a suite of tests/ that does not return what CHECK_DONE says: it cannot fail;
- a submodule of library/ (every one .gitmodules lists) pointing at a commit
  that is no `vX.Y.Z` tag of its repository (a release of the app follows the
  releases of its libraries; main may follow a commit).
  Tags that cannot be listed (no network) are an error too: the pin is not
  known to be a release. With --allow-unreleased-pins (CI, and `make check`)
  it is a warning, and tags that cannot be listed a note;

Usage: tools/check_sources.py [--allow-unreleased-pins] [repo-root]
"""
import glob
import os
import re
import subprocess
import sys

ARGS = [a for a in sys.argv[1:] if not a.startswith("--")]
ALLOW_UNRELEASED_PINS = "--allow-unreleased-pins" in sys.argv[1:]
ROOT = ARGS[0] if ARGS else "."
errors = []

INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.M)


def sources(folder):
    for path in sorted(glob.glob(f"{ROOT}/{folder}/**/*", recursive=True)):
        if path.endswith((".c", ".cpp", ".h", ".hpp")):
            yield os.path.relpath(path, ROOT).replace(os.sep, "/"), open(path, encoding="utf-8").read()


# ------------------------------------------------------------ the kit
# What the kit may include of the app: its identity (names, version, modes, links)
# and its settings. Everything else of the app reaches the kit through
# ui::hooks.
APP_CONTRACT = {"app.hpp", "app_id.h", "util/config.hpp"}
# The kit's other half is the submodule library/boreale-kit (its own CI checks it).
kit_files = {rel[len("source/kit/"):] for rel, _ in sources("source/kit")} | \
            {rel[len("library/boreale-kit/source/"):] for rel, _ in sources("library/boreale-kit/source")}
# boreale-link (library/boreale-link), the C layer the kit stands on, as on Aurore.
link_files = set(os.listdir(os.path.join(ROOT, "library/boreale-link/source"))) \
    if os.path.isdir(os.path.join(ROOT, "library/boreale-link/source")) else set()
for rel, text in sources("source/kit"):
    here = os.path.dirname(rel[len("source/kit/"):])
    for inc in INCLUDE.findall(text):
        if inc in APP_CONTRACT or inc in kit_files or inc in link_files:
            continue
        # A relative include ("../core/x.h", "sim_state.h") inside the kit.
        if os.path.normpath(os.path.join(here, inc)) in kit_files:
            continue
        if inc.startswith(("Aurore", "nanovg", "yoga", "fmt/")) or inc == "check.h":
            continue
        errors.append(f'{rel} includes "{inc}", which is the app\'s: the kit includes only itself, '
                      f'{" and ".join(sorted(APP_CONTRACT))} (ask the app through ui/app_hooks.hpp)')

# --------------------------------------------------------------- layers
# Below the screens: never activity/ nor tab/.
LOWER = ["source/kit/ui", "source/kit/view", "source/ui", "source/view", "source/util"]
UPWARD = re.compile(r'^\s*#\s*include\s+"((?:activity|tab)/[^"]+)"', re.M)

# A flow that opens its own screen includes it (the flow is the screen's way
# in); nothing else of action/ includes a screen.
ACTION_SCREENS = {
    "source/action/game_page.cpp": {"activity/game_activity.hpp"},                  # a game's page
    "source/action/account_flow.cpp": {"activity/server_account_activity.hpp",      # the kit's account screen
                                       "activity/server_info_activity.hpp"},        # and its server page
    "source/action/direct_flow.cpp": {"activity/direct_link_activity.hpp"},         # the kit's screen of two linked consoles
    "source/action/save_sync_flow.cpp": {"activity/recovery_phrase_activity.hpp"},  # the kit's screen of the save key's phrase
}

for folder in LOWER:
    for rel, text in sources(folder):
        for inc in UPWARD.findall(text):
            errors.append(f'{rel} includes "{inc}": {folder}/ is below the screens (ask them through ui/app_hooks.hpp)')
# A sheet never opens on a line that deletes: action/safe_sheet orders them.
for rel, text in sources("source"):
    if rel == "source/action/safe_sheet.cpp" or not rel.endswith((".cpp", ".hpp")):
        continue
    if "ui::pick_actions(" in text:
        errors.append(f"{rel} calls ui::pick_actions: safe_sheet::open instead, which never opens on a line that deletes")
seen = set()
for folder in ("source/action",):
    for rel, text in sources(folder):
        allowed = ACTION_SCREENS.get(rel, set())
        for inc in UPWARD.findall(text):
            seen.add((rel, inc))
            if inc not in allowed:
                errors.append(f'{rel} includes "{inc}": a flow includes only a screen it opens '
                              "(else through ui/app_hooks.hpp; or list it in tools/check_sources.py, ACTION_SCREENS)")
for rel, allowed in sorted(ACTION_SCREENS.items()):
    for inc in sorted(allowed - {i for r, i in seen if r == rel}):
        errors.append(f'tools/check_sources.py: ACTION_SCREENS lists "{inc}" for {rel}, which does not include it')

def read(path):
    try:
        return open(f"{ROOT}/{path}", encoding="utf-8").read()
    except OSError:
        errors.append(f"{path} not found")
        return ""


# ------------------------------------------------------------ aurore's tag
def git(*args):
    return subprocess.run(["git", "-C", ROOT, *args], capture_output=True, text=True, timeout=60)


def submodules():
    """[(path, url)] of the submodules .gitmodules lists, in file order."""
    listed = git("config", "-f", ".gitmodules", "--get-regexp", r"^submodule\..*\.path$")
    found = []
    for line in listed.stdout.splitlines():
        name, path = line.split(None, 1)
        url = git("config", "-f", ".gitmodules", "--get", name[:-len("path")] + "url").stdout.strip()
        found.append((path, url))
    return found


def check_library_tag(path, url):
    pin = git("ls-tree", "HEAD", path)
    fields = pin.stdout.split()
    if pin.returncode != 0 or len(fields) < 3 or fields[0] != "160000":
        return  # not a git checkout, or no such submodule
    sha = fields[2]
    if not url:
        errors.append(f".gitmodules has no url for {path}")
        return
    try:
        tags = subprocess.run(["git", "ls-remote", "--tags", url], capture_output=True, text=True, timeout=60)
    except subprocess.TimeoutExpired:
        tags = None
    if tags is None or tags.returncode != 0:
        message = f"the tags of {url} could not be listed, {path}'s pin not checked"
        if ALLOW_UNRELEASED_PINS:
            print("sources check:", message)
        else:
            errors.append(message)
        return
    release = re.compile(r"^refs/tags/v\d+\.\d+\.\d+(\^\{\})?$")
    if not any(line.split()[0] == sha for line in tags.stdout.splitlines() if release.match(line.split()[1])):
        message = (f"{path} points at {sha[:12]}, which is no vX.Y.Z tag of {url.rsplit('/', 1)[-1].removesuffix('.git')}: "
                   "a release of the app follows the releases of its libraries")
        if ALLOW_UNRELEASED_PINS:
            print("WARNING:", message, "(allowed here, a release pull request needs a tag)")
        else:
            errors.append(message)


for lib_path, lib_url in submodules():
    check_library_tag(lib_path, lib_url)

# ------------------------------------------------------------- host tests
# CHECK_DONE (boreale-kit's tests/check.h) hands main() the exit status: not
# returned, the suite says how many checks failed and still passes.
UNRETURNED = re.compile(r"^(?![ \t]*(?://|\*|#))(?![^\n]*\breturn[ \t]+CHECK_DONE\b)[^\n]*\bCHECK_DONE[ \t]*\(", re.M)
for rel, text in sources("tests"):
    for match in UNRETURNED.finditer(text):
        line = text.count("\n", 0, match.start()) + 1
        errors.append(f"{rel}:{line}: CHECK_DONE without `return`: the suite passes whatever its checks say")

for e in errors:
    print("ERROR:", e)
print(f"sources check: {len(errors)} error(s)")
sys.exit(1 if errors else 0)

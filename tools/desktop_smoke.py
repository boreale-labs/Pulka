#!/usr/bin/env python3
"""Headless UI smoke test of the desktop build (simulated backend).

Starts build-desktop/pulka on an X display (Xvfb), opens every tab, the
short screens of Preferences and Connections, Preferences by −, About › Help & diagnostics
and, with the developer mode turned on by seven presses of Y on About's
header, About › Developer and the diagnostic report; it fails if the app
dies on the way (Aurore throws on unknown XML attributes, missing views,
…). Screenshots of each screen are written to the output folder.

The "loading" scenario stops the start-up on the loading screen
(PULKA_SIM_HOLD_LOADING), at its last step, for its screenshot, then quits it with Ⓑ. Every
other scenario waits for the first screen after it, at least 2 s later (the
intro).

The "quit_reading" scenario closes the app while it still reads the installed games, each one slow
(PULKA_SIM_PLAY_MS) as on a console that has two hundred: the read stops there, and no task is left running
when the app is gone. Every scenario fails on a task left running at the end.

The "quit_checking" scenario installs a game of megabytes (PULKA_SIM_SERVERS=together), has its files checked from its
page, each piece slow to read (PULKA_SIM_READ_MS) as a game of gigabytes is on a console, and closes the app
meanwhile: the check ends at the piece it is at.

The "kept_games" scenario reads the installed games from a console as slow as a real one (PULKA_SIM_GAME_MS): the
Library lists them at once and says the read goes on; then a second start, which has them all from what the first
one kept on the SD card (cache/installed.json) and asks the console for none of them again.

The "atlas" scenario lets the demo's Atlas files come (the other scenarios turn them off, PULKA_SIM_NO_ATLAS) and
opens, in the Catalogue ordered by the best known, the game the demo's Atlas says most of: its sheet with the score, its
series row, its Details tab with the reviews' tiles; then the charts, from Home's row of them.

The "nup" scenario is a Switch 2 (a Switch 1 is not shown NUP packages): it places a game the demo serves as one,
the file goes to Games (no .part left, placed.json written) and the game's page says so. A Switch game follows: with no
launcher on the card it asks first, then places the NSP in Games too. Last, an NSZ with nx2-flow alone on the card, which
does not read it: asked whether to convert, converted, the NSP placed and the downloaded file gone.

The "peers" scenario installs the demo's homebrew that another console of the network has too (PULKA_SIM_PEER=new):
the question with the fingerprint, refused (the file comes from the server), then the console pinned, listed in
Connections › Exchange with other consoles and forgotten there; on an older firmware (PULKA_SIM_FW), so the Catalogue warns about
a game made for a newer system and refuses the one whose package states it.

The "parental" scenario installs the same homebrew with that console there and the parental controls restricting
communicating with others (PULKA_SIM_COMM=restricted): no question, the file from the server, the reason at the end;
then sharing turned on in Connections, which says it is paused and why.

The "console" scenario installs a homebrew the demo's server has in two versions, one for each console
(PULKA_SIM_PEER=switch2). This Switch 1 is listed its own alone, which says it needs a newer firmware than this
console's (PULKA_SIM_FW) and is asked about first. With PULKA_SIM_KAIHEN=1 the console is a Switch 2 asked to show the
Switch 1 homebrew, which it lists apart: that one is refused, then swapped for the right one.

The run fails when the app's freeze watch counted a freeze of the UI thread (250 ms or more locally,
600 ms or more on a GitHub runner, the loading scene apart); the last lines of the log name where.

The "hiddentabs" scenario starts with Library and About hidden (Start on: Library, so Home opens): the rail without them,
the arrows skipping them, then Preferences › Sidebar showing Library again and hiding Catalogue at once, each
change in the journal.

The "horizon" scenario starts in the Horizon look (Preferences › Appearance): Home on the shore, its lists, a game's page and
what is taken of it, the Library, the Catalogue, the downloads paused and where the time of one went, the sheet ＋ opens,
Preferences on its own screen, then Boréale, which brings the sidebar back.

The "game_page" scenario stays on a game's page, in the Horizon look: an update and an add-on to get, the game started from there,
what comes followed there, paused and resumed, then the page of a game that has everything; its whole page.

The "editions" scenario is a Switch 2 (PULKA_SIM_KAIHEN=0: a Switch 1) on the page of a game the server also has as a
Switch 2 Edition: the Switch 2 is offered the edition beside the base game and places the one chosen in Games, the Switch 1
is shown the first Switch game alone.

The "tips" scenario has a server that says it limits the account (PULKA_SIM_PACE): the line that says so under the download, what is
behind it, then the line put away, which config.json keeps.

The "firstlook" scenario is a new install with nothing chosen: the look asked, Boréale taken with its Landscape palette, then the
looks changed for one another in Preferences, each with its own palette. The "earlierlook" one starts on the settings of a build from
before Pulka asked: its look and colours kept until the choice, Horizon taken; then the same file again, the look kept with Ⓑ,
and a start that asks nothing.

The "sheet" scenario opens a game the demo server has a title sheet for (SPEC.md § 7): its page with the server's banner, short text and
the room it takes once installed, its Details tab with its age ratings, another game's Updates tab with the version names.

The "signin" scenario starts with an access the server no longer takes (PULKA_SIM_SIGN_IN=closed): the question, the
shared sign-in screen approved by its code, the console signed out from its account on the server, then signed in with an
invitation, which must not be in the log.

The "signin_catalogue" scenario opens on the Catalogue without an access to its server (PULKA_SIM_SIGN_IN=ok): one question,
the sign-in approved, then the games, nothing asked again.

The "signin_declined" scenario starts the same way and declines: the Library, which can do without the server, does not ask
again; the Catalogue, which cannot, does.

The "account" scenario starts signed in from before the account was asked for (PULKA_SIM_SIGN_IN=early): the bell's line,
the account as the server gives it then, signed in again from there, the whole account, then the server's own page.

The "messages" scenario starts with a message of the demo server not read (PULKA_SIM_MESSAGES=new): the bell's line, the
messages, the earlier ones, one written and one removed, then nothing left for the bell, and the account from Connections.

The "server_backup" scenario starts signed in from before Pulka's encrypted backups were asked for (PULKA_SIM_BACKUPS=old):
the bell's line, signed in again from Connections, the agreement, the recovery phrase written down and checked, a backup
sent (what the server got names nothing), a setting and the wishlist changed then back from it, the backups stopped; then
two more starts: the backup of the day, and a server that takes no new ones.

The "server_sharing" scenario starts signed in to a server that asks what the console may share (PULKA_SIM_SHARING=on):
the question, nothing sent before it, "Turn it all on" and what then left; a slow download (PULKA_SIM_SPENT) kept for that
server, its figures in the setting from Connections and in the next day's document; that, then the homebrew stopped and erased;
the server deleted, its access and what was shared withdrawn there too; then a start again, the server gone silent.

The "sent_games" scenario starts with three games sent to the console from its server (PULKA_SIM_SENT=on): Home, their
screen, one refused, one downloaded, the last taken at once by the setting, what the server was told of each; then, from the bell,
a start without room, one for an account with an age limit, and one signed in from before Pulka could receive any.

The "wishes" scenario starts with a wishlist of the account on the server (PULKA_SIM_WISHES=on): nothing sent before the
answer, one list agreed to from the bell, the whole list, a game removed here and gone there, one added there and shown here,
the list deleted from the server; then a start signed in from before Pulka could share it.

The "releases" scenario gives the three games of the demo's wishlist that no server has, and Atlas' dates.json as an example
(written in the cache): one to come on a day, one announced for a year, one out since it was wished for. Home's list,
the whole list, the sheet of the first with its eShop page as a code, and the bell's line for the one that is out.

The "server_charts" scenario has a server that ranks its games (PULKA_SIM_RANKINGS=1): Home's row on its most played, its
four charts above Atlas' ones, each with its own, a game's page with its places, a section of the Catalogue in the server's
order; the light theme; then a server that asks to count games and has no list yet, which says why.

The "two_servers" scenario has a second server beside the demo's (PULKA_SIM_SERVERS=2), in the Horizon look: add-ons the second alone
has for a game of the console, a package both have asked once, a game's page with what each has of it, each package from its own
server, the Catalogue a row a server, then one of them alone, the homebrew of both.

The "server_lost" scenario has the first of two servers slow to answer, then gone in the middle of a package (PULKA_SIM_SERVERS=late,
PULKA_SIM_CUT), in the Horizon look: the second one's games shown meanwhile, the download going on from it where it stood.

The "two_at_once" scenario has two servers that list the pieces of the same big package (PULKA_SIM_SERVERS=together), in the
Horizon look: each gives a part of it at the same time, the line and the menu that say so while it runs, then who gave what.

The "linked" scenario has PlayGuard on the console, another author's app already allowed and one asking, in the Boréale look:
Connections, the linked apps, the page of each, then the apps and companions that go with Pulka.

The "companion" scenario has a server that names another one of the same person (PULKA_SIM_SERVERS=companion), in the Horizon look:
the bell's line, the question, a no kept in Connections, then a yes from there, the server added without anything typed, and a
package that goes on from it when the first server goes away (PULKA_SIM_CUT).

The "mirrors" scenario has a server whose first mirror sends other bytes than the file's (PULKA_SIM_MIRRORS=wrong), in the Horizon
look: a package installed all the same, from the second mirror, each chunk checked, and its menu that says who gave it.

The "without_server" scenario has a server that no longer answers once its catalogue was read, and whose mirrors take this
console's permit (PULKA_SIM_MIRRORS=on, PULKA_SIM_AWAY=now), in the Horizon look: a package installed from them all the same, its
games shown as last read once the Catalogue is read again, what is said of it, and the setting in Connections.

The "nearby" scenario has a server that lets its consoles give each other the games they installed (PULKA_SIM_MIRRORS=near),
in the Horizon look: both settings off at first, a game installed, taking from the consoles nearby turned on, then giving
chosen for the consoles of the account, the game ready to be given, and what each setting is for; then the direct link
turned on and its screen: the two ways, the wait, the two consoles linked (the radio is simulated) and the link closed.

The "sources" scenario is on the homebrew of the Catalogue, in the Horizon look: a second source added by its address, asked first and
said not to be checked; one homebrew installed from each, their files those the source announced, asked first when it writes where
the console starts from, and once, by holding, when it may block the console; one removed.

The "camp" scenario passes a camp of Bivouac between the console and a phone, in the Horizon look (PULKA_SIM_CAMP: a port and
a code always the same, which this script sends a camp to as a phone's browser would): the code of what is installed; a wrong
code refused, then the camp that is sent, its names nobody knows left out, nothing ticked; two installed, the one that may block the console
asked once, by holding.

The "save_restore" scenario backs up the save of a game, changes it and puts the copy back (the save replaced is kept and
offered in turn); with PULKA_SIM_KAIHEN=1, a Switch 2, the restore is refused and the save left as it is.
The "server_down" scenario has a server that never answers, in the Horizon look: a game of the console still has its page and
what can be done with it, none of its lists opening on what deletes, and the Catalogue says in the app's language what is wrong.

The "waiting_line" scenario has a server that serves as many downloads as it can (PULKA_SIM_LINE=on), in the Horizon look: a package
asked, its place in the line and the wait, the pass that goes first used, and the package installed by itself once its turn comes.

The "line_mirrors" scenario has that full server with mirrors that hold every package but the first asked
(PULKA_SIM_MIRRORS=some): the first game waits for its turn, and the second, asked meanwhile, is installed from a mirror
while the place is kept.

The "maintenance" scenario has a server that goes into maintenance once its catalogue was read (PULKA_SIM_MAINTENANCE=short),
in the Horizon look: the Catalogue still there and what it says, a package asked meanwhile, which waits and is installed by
itself once it is over, and the focus back on the pill it left from.

The "cleartext" scenario is what is asked before anything goes without encryption: a server's address typed in http://,
refused, then TLS turned off for a broker on the Internet, accepted, and the reminder it leaves.

Usage: tools/desktop_smoke.py <out-dir> [loading|atlas|journal|nup|hiddentabs|sheet|peers|parental|console|signin|signin_catalogue|signin_declined|account|messages|server_backup|server_sharing|server_services|sent_games|wishes|server_charts|server_down|maintenance|waiting_line|line_mirrors|two_servers|server_lost|companion|mirrors|sources|camp|horizon|game_page|tips|firstlook|earlierlook|editions|save_restore|save_sync|suspended|linked|cleartext|server_services]   (needs DISPLAY, xdotool, ImageMagick)
Environment knobs of the simulated backend (PULKA_SIM_*) are passed
through; the console time is fixed (PULKA_SIM_NOW, TZ), the focus glow
still (PULKA_SIM_STILL_FOCUS) and the header's version badge on one
development build (PULKA_SIM_VERSION) and the demo's server at once
(PULKA_SIM_SPEED) unless set. A build with the demo (`make desktop`)
starts with its server and games; PULKA_SIM_NO_DEMO=1 as a new console.
SMOKE_THEME (light, dark): the "horizon" scenario's theme, for the README's
screens (tools/readme_screenshots.py).
SMOKE_LOOK (horizon, boreale): the look the "tips" scenario runs in.
"""
import atexit
import base64
import ctypes
import ctypes.util
import glob
import hashlib
import hmac
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, "build-desktop", "pulka")
OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "smoke")
SCENARIO = sys.argv[2] if len(sys.argv) > 2 else ""
LOADING = SCENARIO == "loading"
QUIT_READING = SCENARIO == "quit_reading"
QUIT_CHECKING = SCENARIO == "quit_checking"
KEPT_GAMES = SCENARIO == "kept_games"
ATLAS = SCENARIO == "atlas"
JOURNAL = SCENARIO == "journal"
NUP = SCENARIO == "nup"
HIDDENTABS = SCENARIO == "hiddentabs"
PEERS = SCENARIO == "peers"
LINKED = SCENARIO == "linked"
if LINKED:   # the kit's, and only this scenario needs the submodule
    sys.path.insert(0, os.path.join(ROOT, "library", "boreale-kit", "tools"))
    import linked_apps_fixture  # noqa: E402
CLEARTEXT = SCENARIO == "cleartext"
PARENTAL = SCENARIO == "parental"
CONSOLE = SCENARIO == "console"
SIGNIN = SCENARIO == "signin"
SIGNIN_CATALOGUE = SCENARIO == "signin_catalogue"
SIGNIN_DECLINED = SCENARIO == "signin_declined"
ACCOUNT = SCENARIO == "account"
SUSPENDED = SCENARIO == "suspended"
MESSAGES = SCENARIO == "messages"
SERVER_BACKUP = SCENARIO == "server_backup"
SERVER_SHARING = SCENARIO == "server_sharing"
SERVER_TERMS = SCENARIO == "server_terms"
SERVER_SERVICES = SCENARIO == "server_services"
TERMS_DOWNLOAD = SCENARIO == "terms_download"
SENT_GAMES = SCENARIO == "sent_games"
WISHES = SCENARIO == "wishes"
RELEASES = SCENARIO == "releases"
SERVER_CHARTS = SCENARIO == "server_charts"
SHEET = SCENARIO == "sheet"
HORIZON = SCENARIO == "horizon"
GAME_PAGE = SCENARIO == "game_page"
TIPS = SCENARIO == "tips"
SERVER_DOWN = SCENARIO == "server_down"
MAINTENANCE = SCENARIO == "maintenance"
WAITING_LINE = SCENARIO == "waiting_line"
LINE_MIRRORS = SCENARIO == "line_mirrors"
TWO_SERVERS = SCENARIO == "two_servers"
SERVER_LOST = SCENARIO == "server_lost"
COMPANION = SCENARIO == "companion"
MIRRORS = SCENARIO == "mirrors"
TWO_AT_ONCE = SCENARIO == "two_at_once"
WITHOUT_SERVER = SCENARIO == "without_server"
NEARBY = SCENARIO == "nearby"
SOURCES = SCENARIO == "sources"
CAMP = SCENARIO == "camp"
FIRSTLOOK = SCENARIO == "firstlook"
EARLIERLOOK = SCENARIO == "earlierlook"
EDITIONS = SCENARIO == "editions"
SAVE_RESTORE = SCENARIO == "save_restore"
SAVE_SYNC = SCENARIO == "save_sync"
SWITCH2_AGENT = SCENARIO == "switch2_agent"
if SCENARIO not in ("", "loading", "quit_reading", "quit_checking", "kept_games", "atlas", "journal", "nup", "hiddentabs", "sheet", "peers", "parental", "console", "signin", "signin_catalogue", "signin_declined", "account", "messages", "server_backup", "server_sharing", "server_terms", "server_services", "terms_download", "sent_games", "wishes", "releases", "server_charts", "server_down", "maintenance", "waiting_line", "line_mirrors", "two_servers", "server_lost", "two_at_once", "companion", "mirrors", "without_server", "nearby", "sources", "camp", "horizon", "game_page", "tips", "firstlook", "earlierlook", "editions", "switch2_agent", "save_restore", "save_sync", "suspended", "linked", "cleartext", "folders"):
    print("unknown scenario:", SCENARIO)
    sys.exit(2)
os.makedirs(OUT, exist_ok=True)
run_dir = os.path.join(OUT, "run")
shutil.rmtree(run_dir, ignore_errors=True)   # a first start: no settings, no logs
os.makedirs(run_dir, exist_ok=True)
# Another Boréale homebrew on the SD card, with something to say (for
# information, so the bell's number stays Pulka's own): a fictional one,
# its .nro, its registry entry and its bell.
other_sd = os.path.join(run_dir, "pulka_data", "sd")
for rel, text in (
    ("switch/Lantern/Lantern.nro", "NRO0"),
    ("config/boreale/apps/lantern.conf", "schema=1\nname=Lantern\nversion=0.3.0\n"),
    # The update check made for all found a newer Lantern: the bell says so.
    ("config/boreale/updates.conf", "schema=1\nchecked=1\nlatest.lantern=0.4.0\n"),
    ("config/boreale/notices/lantern.json",
     '{"schema":1,"module":"lantern","nro":"switch/Lantern/Lantern.nro","notices":[{"id":"dl","level":"progress",'
     '"title":"Downloading Star Kart Racers","detail":"2 of 3 files","lang":"en-US","progress":40,"route":"downloads"}]}'),
):
    os.makedirs(os.path.dirname(os.path.join(other_sd, rel)), exist_ok=True)
    open(os.path.join(other_sd, rel), "w").write(text)

# The "journal" scenario also finds a journal exported by an earlier build.
old_exports = os.path.join(run_dir, "pulka_data", "logs", "exports")
OLD_EXPORT = "journal-20261101-101500.txt"
if JOURNAL:
    os.makedirs(old_exports, exist_ok=True)
    open(os.path.join(old_exports, OLD_EXPORT), "w").write("10:15:00 I app: an earlier export\n")

# And what the bell had read, as an earlier build kept it.
old_read = os.path.join(run_dir, "pulka_data", "notices_read.txt")
if JOURNAL:
    open(old_read, "w").write("schema=1\nkit.update:0123abcd\n")

# The "journal" scenario starts in developer mode with the journal at Verbose,
# so Help and about › Logs and reports offers every level and the Journal screen has lines.
if JOURNAL:
    open(os.path.join(run_dir, "pulka_data", "config.json"), "w").write(
        '{"schema": 1, "dev_mode": true, "log_level": "verbose"}\n')

# The "hiddentabs" scenario: Library and About hidden, and Library chosen to start on (Home opens instead).
if HIDDENTABS:
    open(os.path.join(run_dir, "pulka_data", "config.json"), "w").write(
        '{"schema": 1, "hidden_tabs": ["library", "about"], "start_tab": "library"}\n')

# The "signin_catalogue" and "signin_declined" scenarios: the Catalogue first, which reads its server while the start does too.
if SIGNIN_CATALOGUE or SIGNIN_DECLINED:
    open(os.path.join(run_dir, "pulka_data", "config.json"), "w").write('{"schema": 1, "start_tab": "catalogue"}\n')

# The "terms_download" scenario: a package of the demo's server, asked in an earlier run.
if TERMS_DOWNLOAD:
    there = os.path.join(os.path.dirname(os.path.abspath(APP)), "demo")
    item = json.load(open(os.path.join(there, "lantern", "apps.json")))["items"][0]
    json.dump({"schema": 1, "jobs": [{"id": "0123456789abcdef", "name": item["name"], "game": item["name"],
                                       "url": "https://demo.pulka.example" + item["file"], "server": "de0de0de0de0de00",
                                       "title_id": int(item["title_id"], 16), "size": item["size"], "sha256": item["sha256"],
                                       "state": "waiting"}]},
              open(os.path.join(run_dir, "pulka_data", "queue.json"), "w"))

# The "horizon" scenario: the look with its places over a landscape.
if HORIZON or GAME_PAGE or TIPS or SERVER_DOWN or MAINTENANCE or WAITING_LINE or LINE_MIRRORS or TWO_SERVERS or SERVER_LOST or TWO_AT_ONCE or COMPANION or MIRRORS or WITHOUT_SERVER or NEARBY or SENT_GAMES or WISHES or RELEASES or SOURCES or CAMP or SAVE_RESTORE or SAVE_SYNC:
    open(os.path.join(run_dir, "pulka_data", "config.json"), "w").write(
        json.dumps({"schema": 1, "theme": os.environ.get("SMOKE_THEME", "dark"),
                    "look_extra": {"schema": 1, "values": {"kit/appearance": os.environ.get("SMOKE_LOOK", "horizon")}}}) + "\n")

# The "releases" scenario: the dates of the demo's wishes, what was told of them, and Atlas' dates.json, as if fetched before.
if RELEASES:
    data = os.path.join(run_dir, "pulka_data")
    os.makedirs(os.path.join(data, "cache"), exist_ok=True)
    COMING, VAGUE, OUT_NOW = "0100DE0000190000", "0100DE00001B0000", "0100DE00001C0000"   # the demo's own wishes
    json.dump({"schema": 1, "games": {g: {"since": 20260920} for g in (COMING, VAGUE, OUT_NOW)}},
              open(os.path.join(data, "releases.json"), "w"))
    json.dump({"schema": 1, "platform": "switch", "generated": "2026-10-05", "source": "made up for the demo", "games": {
        COMING: {"name": "Sky Kingdom: Echoes Below", "eshop": {"US": [20261112, "70010000000001"]}},
        VAGUE: {"name": "Moonlit Meadows", "expected": [20270101, "year"]},
        OUT_NOW: {"name": "Crystal Depths", "eshop": {"US": [20261005, "70010000000002"]}},
    }}, open(os.path.join(data, "cache", "dates.json"), "w"))

# The "editions" scenario: a Switch 2 by default (PULKA_SIM_KAIHEN=0 for a Switch 1).
if EDITIONS:
    open(os.path.join(run_dir, "pulka_data", "config.json"), "w").write(
        json.dumps({"schema": 1, "theme": os.environ.get("SMOKE_THEME", "dark"),
                    "look_extra": {"schema": 1, "values": {"kit/appearance": os.environ.get("SMOKE_LOOK", "horizon")}}}) + "\n")

# The "server_down" scenario: the demo's server silent from the start (source/sim/sim_lantern_telemetry.cpp).
if SERVER_DOWN:
    os.makedirs(os.path.join(run_dir, "pulka_data", "sim_lantern"), exist_ok=True)
    open(os.path.join(run_dir, "pulka_data", "sim_lantern", "down"), "w").close()

# The "earlierlook" scenario: the settings of a build from before the look was asked, with a palette of their own.
config_file = os.path.join(run_dir, "pulka_data", "config.json")
OCEAN = "builtin:ocean"
EARLIER = json.dumps({"schema": 1, "theme": "dark", "theme_file": OCEAN, "seen_version": "1.0.0"})
if EARLIERLOOK:
    open(config_file, "w").write(EARLIER)

# The look of a new install is Horizon, and its first start asks for one: the
# scenarios walk through the Boréale look, chosen already, unless they say
# another one. "firstlook" and "earlierlook" are the ones that are asked.
if not FIRSTLOOK and not EARLIERLOOK:
    seeded = json.load(open(config_file)) if os.path.exists(config_file) else {"schema": 1}
    seeded.setdefault("look_extra", {"schema": 1, "values": {}})["values"].setdefault("kit/appearance", "boreale")
    if CONSOLE and os.environ.get("PULKA_SIM_KAIHEN") == "1":
        seeded["show_switch1_homebrew"] = True   # hidden unless asked for on a Switch 2: this scenario is about them
    with open(config_file, "w") as f:
        json.dump(seeded, f)

def nro(name, version):
    """A program of the SD card that names itself, as the Homebrew Menu reads it."""
    nacp = bytearray(0x4000)
    nacp[:len(name)] = name.encode()
    nacp[0x3060:0x3060 + len(version)] = version.encode()
    head = bytearray(0x100)
    head[0x10:0x14] = b"NRO0"
    head[0x18:0x1c] = len(head).to_bytes(4, "little")
    assets = bytearray(0x38)
    assets[:4] = b"ASET"
    assets[0x18:0x20] = len(assets).to_bytes(8, "little")
    assets[0x20:0x28] = len(nacp).to_bytes(8, "little")
    return bytes(head + assets + nacp)


# The "server_sharing" scenario: a homebrew copied by hand, which the document names by its own words, not its file's.
if SERVER_SHARING:
    open(os.path.join(other_sd, "switch", "my copy.nro"), "wb").write(nro("Field Notes", "0.4"))

# The Boréale agent (Connections › Components): an older one on the SD card,
# running, one built from a commit carried in the romfs, and made-up releases:
# the latest needs a newer Pulka, so the one before it is offered.
agent_tid = "4200000000504741"
os.makedirs(os.path.join(other_sd, "atmosphere", "contents", agent_tid), exist_ok=True)
open(os.path.join(other_sd, "atmosphere", "contents", agent_tid, "exefs.nsp"), "w").write("OLD")
open(os.path.join(other_sd, "atmosphere", "contents", agent_tid, "version.txt"), "w").write(
    "version=0.9.0\nsha256=" + hashlib.sha256(b"OLD").hexdigest() + "\nsource=boreale-link\nchannel=release\n")
bundled_dir = os.path.join(run_dir, "bundled")
os.makedirs(os.path.join(bundled_dir, "agent"), exist_ok=True)
open(os.path.join(bundled_dir, "agent", "exefs.nsp"), "w").write("NEW")
os.makedirs(os.path.join(other_sd, "config", "boreale"), exist_ok=True)
open(os.path.join(other_sd, "config", "boreale", "link.conf"), "w").write(
    "schema=1\nenabled=1\nhost=broker.example.org\nport=8883\ntls=1\nusername=console\npassword=secret\n")
open(os.path.join(bundled_dir, "agent", "version.txt"), "w").write(
    "version=1.0.0\ncommit=abcdef0\nsha256=" + hashlib.sha256(b"NEW").hexdigest() + "\nsource=boreale-link\nchannel=main\n")
agent_compat = os.path.join(run_dir, "agent_compat.json")
with open(agent_compat, "w") as f:
    json.dump({"schema": 1, "tried": [], "apps": {"pulka": [{"version": "3.0.0", "library": "2.0.0", "protocols": {"relay": 2}}]},
               "agents": [{"version": v, "protocols": {"relay": relay, "ipc": 4}, "apps": {"pulka": app}}
                          for v, relay, app in (("2.0.0", 2, "3.0.0"), ("1.2.0", 1, "0.1.0"), ("0.9.0", 1, "0.1.0"))]}, f)

env = dict(os.environ, LIBGL_ALWAYS_SOFTWARE="1")
env["PULKA_SIM_BUNDLED"] = bundled_dir
env["PULKA_SIM_MODULES"] = "agent:running"
env["PULKA_SIM_AGENT_RELEASE"] = agent_compat
# ImageMagick 7 keeps the version 6 commands (import, convert, montage) as
# aliases of `magick` that warn on every call; version 6 has no `magick`.
IM = ["magick"] if shutil.which("magick") else []
# One console time and time zone for every run, so the screenshots can be
# compared with the reference ones (library/boreale-kit/tools/visual_check.py): Thursday
# 8 October 2026, 16:00 UTC. Only the footer clock follows the host.
env.setdefault("PULKA_SIM_NOW", "1791475200")
env.setdefault("TZ", "UTC")
# The focus highlight without its moving glow (ui/cadran_frame.cpp).
env.setdefault("PULKA_SIM_STILL_FOCUS", "1")
# And no Christmas decor, whatever the date of the run.
env.setdefault("PULKA_SIM_NO_FESTIVE", "1")
env["PULKA_SIM_FREEZE_WATCH"] = "1"   # the kit's freeze watch in every scenario, developer mode or not
env["PULKA_SIM_FOCUS_LOG"] = "1"     # each line focused, by its words (go_to())
# Aurore writes there, on every loop, its number and whether the screen has
# settled (AURORE_SETTLE_FILE, a build with AURORE_DEV_TOOLS): pause() waits
# for that instead of a fixed time.
SETTLE = os.path.join(OUT, "settle.txt")
env["AURORE_SETTLE_FILE"] = SETTLE
# One made-up development build, not this build's version and commit
# (app.cpp): the header's version badge stays the same from one build to the
# next.
env.setdefault("PULKA_SIM_VERSION", "1.0.0:1a2b3c4")
# No network: the update check answers at once.
env.setdefault("PULKA_SIM_LATEST", "offline")
# Atlas' files are not fetched either: Home shows the demo's, not the ones of the day (the "atlas" scenario has the demo's).
if ATLAS or SERVER_CHARTS:
    env.setdefault("PULKA_SIM_NO_SHIPPED_ATLAS", "1")    # the demo's files are older than the shipped ones: they would be turned away
else:
    env.setdefault("PULKA_SIM_NO_ATLAS", "1")
# The demo's server at once (docs/contributing/simulator.md): every icon of
# the Catalogue there for its screenshot.
if HORIZON:
    env.setdefault("PULKA_SIM_SPEED", "40")   # slow enough for a download to be seen, and paused
    env.setdefault("PULKA_SIM_SPENT", "1800,9,150,14,12")   # what a slow one measured: the demo's are too short
if GAME_PAGE:
    env.setdefault("PULKA_SIM_SPEED", "8")    # the time to pause it, and to see it go
if EDITIONS:
    env.setdefault("PULKA_SIM_KAIHEN", "1")   # a Switch 2; PULKA_SIM_KAIHEN=0 plays the same on a Switch 1
if NUP:
    env["PULKA_SIM_KAIHEN"] = "1"             # a Switch 1 is not shown them
    env["PULKA_SIM_HBLOADER"] = "1"           # "Open in…" hands over to a launcher
if TIPS:
    env.setdefault("PULKA_SIM_SPEED", "2")    # still running once everything about it has been read
    env.setdefault("PULKA_SIM_SPENT", "900,9,150,14,12")
    env.setdefault("PULKA_SIM_PACE", "limited;on=account;for=7200")
if SERVER_LOST or COMPANION:
    env.setdefault("PULKA_SIM_SPEED", "8")    # the time to see where the rest comes from
elif TWO_AT_ONCE:
    env.setdefault("PULKA_SIM_SPEED", "96")   # each server's: the time to try the second and to see both
env.setdefault("PULKA_SIM_SPEED", "0")
if LOADING:
    env["PULKA_SIM_HOLD_LOADING"] = "1"
if KEPT_GAMES:
    env["PULKA_SIM_GAME_MS"] = "1600"   # a game's name and icon, then its size: three seconds a game
if QUIT_READING:
    env["PULKA_SIM_PLAY_MS"] = "1500"   # a game: longer than half the app's wait for its tasks at the end
if QUIT_CHECKING:
    env["PULKA_SIM_READ_MS"] = "2000"   # a piece of a game's files: three of them are longer than the app's wait for its tasks at the end
if PEERS:
    env.setdefault("PULKA_SIM_PEER", "new")
    env.setdefault("PULKA_SIM_FW", "20.5.0")
if PARENTAL:
    env.setdefault("PULKA_SIM_PEER", "new")
    env.setdefault("PULKA_SIM_COMM", "restricted")
if SIGNIN:
    env.setdefault("PULKA_SIM_SIGN_IN", "closed")   # an access the server no longer takes, then approvals
if SIGNIN_CATALOGUE or SIGNIN_DECLINED:
    env.setdefault("PULKA_SIM_SIGN_IN", "ok")       # no access at the start, then approvals
if ACCOUNT:
    env.setdefault("PULKA_SIM_SIGN_IN", "early")    # an access from before the account was asked for, then approvals
if MESSAGES:
    env.setdefault("PULKA_SIM_MESSAGES", "new")
if SUSPENDED:
    env.setdefault("PULKA_SIM_SUSPENDED", "reason")
    env.setdefault("PULKA_SIM_MESSAGES", "new")
if SERVER_BACKUP:
    env.setdefault("PULKA_SIM_BACKUPS", "old")      # an access from before the backups were asked for, then approvals

if SERVER_SHARING:
    env.setdefault("PULKA_SIM_SHARING", "on")
    env.setdefault("PULKA_SIM_SPENT", "900,9,150,14,12")   # what a slow one measured: the demo's are too short

if SERVER_SERVICES:
    env.setdefault("PULKA_SIM_SERVICES", "proposed")

if SERVER_TERMS or TERMS_DOWNLOAD:
    env.setdefault("PULKA_SIM_SHARING", "requires")
if SERVER_TERMS:
    env.setdefault("PULKA_SIM_MESSAGES", "new")     # its messages too wait for the agreement

if SENT_GAMES:
    env.setdefault("PULKA_SIM_SENT", "on")

if WISHES:
    env.setdefault("PULKA_SIM_WISHES", "on")

if SERVER_CHARTS:
    env.setdefault("PULKA_SIM_RANKINGS", "1")

if MAINTENANCE:
    env.setdefault("PULKA_SIM_MAINTENANCE", "short")
    del env["PULKA_SIM_NOW"]                        # its hours are the host's, and the screens' clock with them

if WAITING_LINE:
    env.setdefault("PULKA_SIM_LINE", "on")

if LINE_MIRRORS:
    env.setdefault("PULKA_SIM_LINE", "on")
    env.setdefault("PULKA_SIM_MIRRORS", "some")

if TWO_SERVERS:
    env.setdefault("PULKA_SIM_SERVERS", "2")

if CAMP:
    env.setdefault("PULKA_SIM_CAMP", "49311/a-code-for-the-smoke")
    # Freed memory overwritten (glibc): a screen that still reads a line of the list it made again ends here, each time.
    env.setdefault("MALLOC_PERTURB_", "165")

if SERVER_LOST:
    env.setdefault("PULKA_SIM_SERVERS", "late")
    env.setdefault("PULKA_SIM_CUT", "40000")        # of Pixel Parade's 100104 bytes

if TWO_AT_ONCE or QUIT_CHECKING:
    env.setdefault("PULKA_SIM_SERVERS", "together")   # a game of megabytes: Pixel Parade

if COMPANION:
    env.setdefault("PULKA_SIM_SERVERS", "companion")
    env.setdefault("PULKA_SIM_CUT", "40000")

if MIRRORS:
    env.setdefault("PULKA_SIM_MIRRORS", "wrong")

if WITHOUT_SERVER:
    env.setdefault("PULKA_SIM_MIRRORS", "on")
    env.setdefault("PULKA_SIM_AWAY", "now")

if NEARBY:
    env.setdefault("PULKA_SIM_MIRRORS", "near")

if CONSOLE:
    env.setdefault("PULKA_SIM_PEER", "switch2")
    env.setdefault("PULKA_SIM_FW", "21.2.0")   # under what the Switch 1 version says it needs

# The "switch2_agent" scenario: a Switch 2 whose SD card has no agent yet, the app carrying its kaiHEN plugin.
if SWITCH2_AGENT:
    env.setdefault("PULKA_SIM_KAIHEN", "1")
    env.setdefault("PULKA_SIM_HEN", "stopped")
    plugin = os.path.join(bundled_dir, "agent-switch2")
    os.makedirs(plugin, exist_ok=True)
    open(os.path.join(plugin, "boreale-link.nso"), "w").write("PLUGIN")
    open(os.path.join(plugin, "toolbox.json"), "w").write('{"name": "Boreale Link", "auto_start": false}')
    open(os.path.join(plugin, "version.txt"), "w").write(
        "version=1.0.0\ncommit=abcdef0\nsha256=" + hashlib.sha256(b"PLUGIN").hexdigest() + "\nsource=boreale-link\nchannel=main\n")

# The "linked" scenario: PlayGuard on the console (its code asked before a change), another author's app
# already allowed with what it did through the agent, and one asking.
if LINKED:
    shared = os.path.join(other_sd, "config", "boreale")
    os.makedirs(os.path.join(shared, "apps"), exist_ok=True)
    open(os.path.join(shared, "apps", "playguard.conf"), "w").write("schema=1\nname=PlayGuard\nversion=1.5.0\n")
    linked_apps_fixture.write(shared)

# The "cleartext" scenario: a broker at an address of the Internet set aside for documentation, TLS on.
if CLEARTEXT:
    shared = os.path.join(run_dir, "pulka_data", "sd", "config", "boreale")
    os.makedirs(shared, exist_ok=True)
    open(os.path.join(shared, "link.conf"), "w").write(
        "schema=1\nenabled=1\nhost=203.0.113.10\nport=1883\ntls=1\nusername=console\npassword=secret\n")

# The "folders" scenario: the card as a build from before left it, config/pulka/ with a theme chosen (the desktop's
# pulka_flat/) and PlayGuard's files not moved yet (playguard_flat/).
FOLDERS = SCENARIO == "folders"
if FOLDERS:
    os.makedirs(os.path.join(run_dir, "pulka_data", "themes", "mine"), exist_ok=True)
    open(os.path.join(run_dir, "pulka_data", "themes", "mine", "theme.theme"), "w").write("name = Mine\n")
    config_path = os.path.join(run_dir, "pulka_data", "config.json")
    before = json.load(open(config_path)) if os.path.exists(config_path) else {"schema": 1}
    before["theme_file"] = "./pulka_flat/themes/mine/theme.theme"
    before.setdefault("kit", {}).setdefault("appearance", "boreale")
    json.dump(before, open(config_path, "w"))
    os.rename(os.path.join(run_dir, "pulka_data"), os.path.join(run_dir, "pulka_flat"))
    os.makedirs(os.path.join(run_dir, "playguard_flat"), exist_ok=True)
    open(os.path.join(run_dir, "playguard_flat", "sync.conf"), "w").write("schema=1\n")

log = open(os.path.join(OUT, "app.log"), "w")


def have(tool):
    return shutil.which(tool) is not None


# Line-buffered output, so app.log is complete at any moment.
cmd = (["stdbuf", "-oL", "-eL"] if have("stdbuf") else []) + [APP]
if have("dbus-run-session"):
    cmd = ["dbus-run-session", "--"] + cmd
# In a group of its own: stopping only dbus-run-session would leave the app
# running, so the whole group gets the signal (stop_app()).
proc = subprocess.Popen(cmd, cwd=run_dir, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)


def stop_app(sig):
    """Sends `sig` to the app's whole process group (dbus-run-session, the
    app and whatever it started)."""
    try:
        os.killpg(proc.pid, sig)
    except ProcessLookupError:
        pass


atexit.register(lambda: stop_app(signal.SIGKILL))   # whatever way the script ends


def alive():
    return proc.poll() is None


# The pauses around a press (the longest: pause() ends them as soon as the
# screen has settled) and before a screenshot (all of it, shot()). Aurore's longest animation (a
# toast coming in) takes 300 ms, and a label starts scrolling after 1.5 s
# focused: a screenshot comes 0.9 s after the last press at most, every
# animation over, no label moving yet.
KEY_BEFORE = 0.35
KEY_AFTER = 0.1
SHOT_WAIT = 0.45


def _settle():
    """The app's loop number and whether its screen has settled, or None (no
    file yet, a build without AURORE_DEV_TOOLS)."""
    try:
        with open(SETTLE) as f:
            loop, ok = f.read().split()
        return int(loop), ok == "1"
    except (OSError, ValueError):
        return None


def pause(most):
    """Waits for the screen to settle: a loop of the app's, begun after this
    call, with no animation, no task, the input free and nothing to redraw
    (Aurore's Application::isSettled()), `most` seconds at most, the fixed
    pause this used to be. A screen that never settles (a label scrolling
    after 1.5 s focused) gets that pause, no more; one that settles at once
    no longer waits it out."""
    end = time.time() + most
    first = _settle()
    if first is None:
        time.sleep(most)
        return
    while time.time() < end:
        now = _settle()
        if now and now[0] > first[0] + 1 and now[1]:
            return
        time.sleep(0.01)


class _Keys:
    """Key presses through XTest (libXtst, which xdotool uses too): the press
    and its release go together, the release with XTest's delay, which the X
    server itself waits. Sent by xdotool with a sleep between them, a release
    could come late on a busy machine, and a key the app sees held 250 ms is
    repeated (Aurore's BUTTOM_REPEAT_TRIGGER)."""

    def __init__(self):
        self.x11 = ctypes.CDLL(ctypes.util.find_library("X11") or "libX11.so.6")
        self.xtst = ctypes.CDLL(ctypes.util.find_library("Xtst") or "libXtst.so.6")
        self.x11.XOpenDisplay.restype = ctypes.c_void_p
        self.x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
        self.x11.XStringToKeysym.restype = ctypes.c_ulong
        self.x11.XStringToKeysym.argtypes = [ctypes.c_char_p]
        self.x11.XKeysymToKeycode.restype = ctypes.c_ubyte
        self.x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
        self.x11.XSync.argtypes = [ctypes.c_void_p, ctypes.c_int]
        self.x11.XCloseDisplay.argtypes = [ctypes.c_void_p]
        self.xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
        self.display = self.x11.XOpenDisplay(env["DISPLAY"].encode())
        if not self.display:
            fail("cannot open the display " + env["DISPLAY"])
        # Closed before the script ends: a client still connected kept
        # xvfb-run's Xvfb alive for seconds, its display taken from the next
        # run's.
        atexit.register(self.close)

    def close(self):
        if self.display:
            self.x11.XCloseDisplay(self.display)
            self.display = None

    def press(self, name, hold):
        code = self.x11.XKeysymToKeycode(self.display, self.x11.XStringToKeysym(name.encode()))
        if not code:
            fail(f"no key {name!r}")
        self.xtst.XTestFakeKeyEvent(self.display, code, 1, 0)
        self.xtst.XTestFakeKeyEvent(self.display, code, 0, round(hold * 1000))
        self.x11.XSync(self.display, 0)   # back once the server has released it

    def close_window(self, window):
        """Asks the window to close (WM_DELETE_WINDOW, what a window manager's
        close button sends) so the app leaves through its own quit path and
        writes the end of its journal; a SIGTERM would not."""
        class Msg(ctypes.Structure):
            _fields_ = [("type", ctypes.c_int), ("serial", ctypes.c_ulong), ("send_event", ctypes.c_int),
                        ("display", ctypes.c_void_p), ("window", ctypes.c_ulong), ("message_type", ctypes.c_ulong),
                        ("format", ctypes.c_int), ("data", ctypes.c_long * 5)]
        x = self.x11
        x.XInternAtom.restype = ctypes.c_ulong
        x.XInternAtom.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
        x.XSendEvent.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_long, ctypes.c_void_p]
        msg = Msg(33, 0, 1, self.display, window, x.XInternAtom(self.display, b"WM_PROTOCOLS", 0), 32)   # ClientMessage
        msg.data[0] = x.XInternAtom(self.display, b"WM_DELETE_WINDOW", 0)
        x.XSendEvent(self.display, window, 0, 0, ctypes.byref(msg))
        x.XSync(self.display, 0)


_keys = None


def key(name, n=1, hold=0.02):
    """Presses `name` n times, each exactly once: waits for the screen to
    settle (pause(), KEY_BEFORE at most: Aurore's animations last 300 ms at
    most), presses it and releases it `hold` seconds later, timed by the X
    server (_Keys) so a busy machine cannot hold it longer, then waits for
    the press to be taken in (pause(), KEY_AFTER at most)."""
    global _keys
    if _keys is None:
        _keys = _Keys()
    for _ in range(n):
        pause(KEY_BEFORE)
        _keys.press(name, hold)
        pause(KEY_AFTER)


def log_lines():
    log.flush()
    return open(os.path.join(OUT, "app.log"), errors="replace").read().splitlines()


def intro_ms():
    """The intro's length the app logged ("start-up: intro, N ms at least", from
    LoadingActivity::INTRO_US), in ms, or None when it logged none. The checks
    read it here, so the duration lives in one place."""
    for l in log_lines():
        m = re.search(r"start-up: intro, (\d+) ms at least", l)
        if m:
            return int(m.group(1))
    return None


def focused():
    """The words of the line that has the focus now (PULKA_SIM_FOCUS_LOG:
    Aurore's cadran/ui/focus_log.cpp), or None."""
    last = None
    for l in log_lines():
        at = l.find("focus: ")
        if at >= 0:
            last = l[at + len("focus: "):]
    return last.replace(" ", " ") if last is not None else None


def go_to(label, direction="Down", most=25):
    """Presses `direction` until the line `label` has the focus (its words, in
    English), `most` times at most."""
    pause(KEY_BEFORE)
    for _ in range(most):
        if focused() == label:
            return
        key(direction)
    if focused() != label:
        fail(f"no line {label!r} reached with {direction} (the focus on {focused()!r})")


def save_key_phrase(data_dir):
    """The recovery phrase of the save key this simulated console keeps sealed, its groups: opened as the kit's
    util/secret_box.cpp does, written as the SDK's SaveKey::phrase()."""
    with open(os.path.join(data_dir, "device.key"), "rb") as f:
        console = f.read()
    with open(os.path.join(data_dir, "sd", "config", "boreale", "backup_key.json"), encoding="utf-8") as f:
        vault = json.load(f)
    box = base64.b64decode(next(k["key"] for k in vault["keys"] if k["id"] == vault["current"])[len("v1:"):])
    sealed_by = hmac.new(console, b"boreale secret box: encrypt", hashlib.sha256).digest()[:16]
    raw = subprocess.run(["openssl", "enc", "-d", "-aes-128-ctr", "-K", sealed_by.hex(), "-iv", box[:16].hex()], input=box[16:-32],
                         capture_output=True, check=True).stdout
    bits = int.from_bytes(raw + hashlib.sha256(b"lantern-save-key" + raw).digest()[:3], "big")
    text = "".join("23456789ABCDEFGHJKLMNPQRSTUVWXYZ"[bits >> 5 * (55 - i) & 31] for i in range(56))
    return [text[i:i + 4] for i in range(0, 56, 4)]


def homebrew_of(server):
    """In the Catalogue's homebrew, its focus on the pill that switches games and homebrew: only this server's, the focus on the origin."""
    key("Left")
    key("Return")
    go_to(server)
    key("Return")
    time.sleep(1.5)


def open_screen(line, direction="Down"):
    """From a menu (Preferences, Connections, Help and about), opens the short
    screen of `line` (its words, in English): the focus on its first line."""
    go_to(line, direction)
    key("Return")
    time.sleep(0.6)              # its entrance over


def setting_help():
    """ZL (Shift+L on the desktop build's keyboard): what the line that has the focus is for."""
    pause(KEY_BEFORE)
    subprocess.run(["xdotool", "keydown", "shift", "keydown", "l", "sleep", "0.05", "keyup", "l", "keyup", "shift"], env=env)
    pause(KEY_AFTER)


def server_page():
    """In the server's menu: the server's own page, the kit's screen."""
    go_to("Manage this server")
    key("Return")
    time.sleep(1.5)              # asked how it answers, its lines follow


def asked(label, name):
    """A question, which never opens on what goes on: pictured, then answered with `label`."""
    time.sleep(1.5)
    shot(name)
    if focused() != "Cancel":
        fail(f"{name}: no question that opens on Cancel (the focus on {focused()!r})")
    go_to(label, "Right", 3)
    key("Return")


def shot(name):
    # The old fixed pause before a screenshot, whatever pause() says: a view
    # drawing itself on the clock without asking for a frame (a fade in a
    # section's title) is out of Aurore's sight. The presses before it are
    # where the time is won.
    time.sleep(KEY_AFTER + SHOT_WAIT)
    subprocess.run(IM + ["import", "-window", "root", os.path.join(OUT, name + ".png")], env=env)
    if not alive():
        fail(f"app exited while showing {name}")


def journal_text():
    """This start's session journal, where the kit's own lines are (they are not all on the standard output)."""
    sessions = glob.glob(os.path.join(run_dir, "pulka_data", "logs", "sessions", "session_*.txt"))
    return open(max(sessions), errors="replace").read() if sessions else ""


def logged(text, wait=0):
    """Whether the app logged `text`; the journal is written now and then: up to `wait` seconds for it."""
    end = time.time() + wait
    while True:
        if any(text in l for l in log_lines()) or text in journal_text():
            return True
        if time.time() >= end:
            return False
        time.sleep(0.25)


def read_json(path):
    """A file Pulka writes meanwhile: it removes the old one before it renames
    the new one (paths::atomic_write, for the card's FAT), so waited for."""
    end = time.time() + 5
    while True:
        try:
            with open(path, encoding="utf-8") as f:
                return json.load(f)
        except FileNotFoundError:
            if time.time() > end:
                raise
            time.sleep(0.05)


def fail(msg):
    print("SMOKE FAILED:", msg)
    print("\n".join(log_lines()[-60:]))
    if alive():
        stop_app(signal.SIGKILL)
    sys.exit(1)


def contact_sheet():
    """Every screen of the run on one image, contact-sheet.png, each under its
    name: a whole scenario can be looked over at a glance (CI keeps it with
    the screenshots). Not a screen: library/boreale-kit/tools/visual_check.py only reads the
    names of the references."""
    shots = sorted(p for p in glob.glob(os.path.join(OUT, "*.png")) if not p.endswith("contact-sheet.png"))
    if not shots:
        return
    subprocess.run(IM + ["montage", "-label", "%t", "-background", "#1f1f1f", "-fill", "white",
                         "-tile", "4x", "-geometry", "320x180+6+6"] + shots + [os.path.join(OUT, "contact-sheet.png")],
                   env=env, capture_output=True)


# The app's freeze watch (kit perf::start_watch, developer mode, which the smoke
# turns on) logs "perf: frozen for N ms [counted]" once a UI-thread freeze of 250 ms
# or more is over (N: how long it lasted), "still frozen after N ms, no frame yet
# [counted]" after 2 s of it, "[loading]" while the loading scene shows (told, not
# counted). The kit's perf::freeze_summary() counts the first kind: so does this.
FREEZE_LIMIT_MS = 250
# A shared CI runner can stall a whole process for a few hundred ms (CPU taken
# by neighbours), in screens that have nothing to do with the diff. There the
# smoke fails from FREEZE_CI_LIMIT_MS: a real freeze (a blocking read, a long
# layout) is far longer, and the workflow runs a scenario once more before it
# counts a freeze-only failure. Locally the kit's 250 ms stays the limit.
# PULKA_SMOKE_FREEZE_MS overrides both.
FREEZE_CI_LIMIT_MS = 600
FROZEN = re.compile(r"frozen for (\d+) ms \[counted\], in: (.*)")


def freeze_fail_ms():
    """The freeze (ms) from which the run fails: below it, a freeze passes."""
    env = os.environ.get("PULKA_SMOKE_FREEZE_MS")
    if env and env.isdigit():
        return max(int(env), FREEZE_LIMIT_MS)
    return FREEZE_CI_LIMIT_MS if os.environ.get("GITHUB_ACTIONS") else FREEZE_LIMIT_MS


def freezes():
    """The counted freezes of the run so far: [(ms, scope stack), ...]."""
    return [(int(m.group(1)), m.group(2).strip()) for m in map(FROZEN.search, log_lines()) if m]


def check_freezes():
    """Fails the run on a counted freeze; the summary line is the kit's format."""
    found = freezes()
    limit = freeze_fail_ms()
    longest = max((ms for ms, _ in found), default=0)
    print("freezes: {} longest_ms: {} limit_ms: {}".format(len(found), longest, limit))
    if found and longest < limit:
        print(f"freeze check: longest {longest} ms is under this run's limit of {limit} ms (shared runner): not a failure")
    elif found:
        fail("{} freeze(s) of the UI thread, {} ms or more, outside the loading scene: {}".format(
            len(found), limit, "; ".join(f"{ms} ms in {stack}" for ms, stack in found[:5])))


EXIT_WAIT_S = 20   # the app's own waits at the end are a few seconds at most; a sanitizer build is slower


def quit_app():
    """Closes the window, waits for the app to leave by itself (its journal
    then ends with the cost line) and checks how it ended: a crash while its
    memory is freed comes after the last line of its journal and leaves every
    screen right. dbus-run-session hands on the app's status, 128 + N for the
    signal N (Popen says -N without it)."""
    global _keys
    if _keys is None:
        _keys = _Keys()
    found = subprocess.run(["xdotool", "search", "--name", "Pulka"], env=env, capture_output=True, text=True)
    ids = found.stdout.split()
    if ids:
        _keys.close_window(int(ids[-1]))
    try:
        status = proc.wait(EXIT_WAIT_S)
    except subprocess.TimeoutExpired:
        fail(f"the app was still running {EXIT_WAIT_S} s after its window was closed")
    if status < 0 or status > 128:
        fail(f"the app crashed as it closed (signal {-status if status < 0 else status - 128})")
    if status:
        fail(f"the app closed with an error (exit status {status})")


# What a scenario's journal may cost (measured 2026-12-16 on a run of this build,
# about a third higher allowed). The kit's last Debug line "journal cost: N lines
# …, B bytes in W writes (… M over 16 ms)" only exists when the file takes Debug,
# which only the journal scenario asks (its other settings would change the
# screens: the level shows in Preferences); the others, at Info, are held to the
# lines and bytes of the file itself, which are the lines the file took.
# scenario: (lines, bytes, writes, writes over 16 ms); None where unknown.
JOURNAL_BUDGET = {
    "": (400, 20500, None, None),   # its walk through the menus of settings (the sources of information among them) and the Library's, three times, and a game's details to their end: a line each focus (PULKA_SIM_FOCUS_LOG)
    "loading": (50, 3000, None, None),
    "linked": (220, 14000, None, None),
    "cleartext": (220, 14000, None, None),
    "quit_reading": (80, 5000, None, None),
    "quit_checking": (200, 13000, None, None),
    "kept_games": (120, 8000, None, None),
    "atlas": (180, 10000, None, None),
    "nup": (260, 17000, None, None),   # two games placed, then a launcher on the card and its games folder set
    "hiddentabs": (300, 16000, None, None),
    "sheet": (200, 12000, None, None),
    "peers": (360, 24000, None, None),
    "parental": (300, 20000, None, None),
    "console": (300, 20000, None, None),
    "signin": (250, 16000, None, None),
    "signin_catalogue": (250, 16000, None, None),
    "signin_declined": (250, 16000, None, None),
    "account": (250, 16000, None, None),
    "messages": (300, 20000, None, None),
    "suspended": (300, 20000, None, None),
    "server_backup": (400, 28000, None, None),
    "save_sync": (400, 28000, None, None),
    "server_sharing": (400, 28000, None, None),
    "sent_games": (400, 28000, None, None),
    "wishes": (300, 20000, None, None),
    "releases": (300, 20000, None, None),
    "server_charts": (300, 20000, None, None),
    "server_down": (200, 14000, None, None),
    "maintenance": (420, 30000, None, None),
    "waiting_line": (300, 22000, None, None),
    "line_mirrors": (300, 22000, None, None),
    "two_servers": (420, 30000, None, None),
    "server_lost": (420, 30000, None, None),
    "two_at_once": (420, 30000, None, None),
    "companion": (420, 30000, None, None),
    "mirrors": (300, 22000, None, None),
    "without_server": (420, 30000, None, None),
    "nearby": (420, 30000, None, None),
    "sources": (420, 30000, None, None),
    "camp": (420, 30000, None, None),
    "server_terms": (600, 40000, None, None),
    "server_services": (300, 20000, None, None),
    "terms_download": (400, 28000, None, None),
    "horizon": (330, 23000, None, None),   # its main screen made three times
    "game_page": (300, 22000, None, None),
    "tips": (250, 17000, None, None),
    "firstlook": (300, 20000, None, None),
    "earlierlook": (200, 12000, None, None),
    "editions": (300, 20000, None, None),
    "switch2_agent": (300, 20000, None, None),
    "folders": (300, 20000, None, None),
    "save_restore": (250, 16000, None, None),
    "journal": (2200, 150000, 60, 2),
}


def check_journal_cost():
    sessions = sorted(glob.glob(os.path.join(run_dir, "pulka_data", "logs", "sessions", "*.txt")))
    if not sessions:
        fail("no session journal written")
    text = open(sessions[-1], errors="replace").read()
    max_lines, max_bytes, max_writes, max_slow = JOURNAL_BUDGET[SCENARIO]
    lines, size, writes, slow = len(text.splitlines()), len(text.encode()), None, None
    m = re.search(r"journal cost: (\d+) lines .*?, (\d+) bytes in (\d+) writes .*?, (\d+) over 16 ms", text)
    if m:
        lines, size, writes, slow = (int(g) for g in m.groups())
    elif "=== end: clean exit ===" not in text:
        fail("the app did not leave cleanly: its journal has no end line")
    # A thread that outlives the app ends it with an error on a console started from a forwarder.
    if "background task(s) still running" in text:
        fail("the app left with a background task still running (its journal says which wait gave up)")
    print(f"journal: {lines} lines (max {max_lines}), {size} bytes (max {max_bytes})"
          + (f", {writes} writes (max {max_writes}), {slow} over 16 ms (max {max_slow})" if m else ""))
    over = [f"{what} {got} > {cap}" for what, got, cap in
            (("lines", lines, max_lines), ("bytes", size, max_bytes), ("writes", writes, max_writes),
             ("writes over 16 ms", slow, max_slow)) if cap is not None and got is not None and got > cap]
    if over:
        fail("the journal costs more than its budget (JOURNAL_BUDGET): " + ", ".join(over))


def finish(after=None):
    """The end of a run; `after`: more starts of the app, once this one is over."""
    quit_app()
    check_freezes()
    check_journal_cost()
    stop_app(signal.SIGTERM)
    try:
        proc.wait(5)
    except subprocess.TimeoutExpired:
        pass
    stop_app(signal.SIGKILL)   # whatever outlived the first signal
    if after:
        after()
    contact_sheet()
    print("desktop smoke test passed:", OUT)
    sys.exit(0)


# The window, then its first frame drawn (not all black).
for _ in range(60):
    if subprocess.run(["xdotool", "search", "--name", "Pulka"], env=env, capture_output=True).returncode == 0:
        break
    if not alive():
        fail("app exited during start-up")
    time.sleep(0.5)
else:
    fail("no window after 30 s")
probe = os.path.join(OUT, "_first_frame.png")
for _ in range(40):
    subprocess.run(IM + ["import", "-window", "root", probe], env=env)
    mean = subprocess.run(IM + ["convert", probe, "-format", "%[fx:mean]", "info:"], capture_output=True, text=True).stdout
    if mean and float(mean) > 0.05:
        break
    if not alive():
        fail("app exited during start-up")
    time.sleep(0.5)
else:
    fail("the window stayed black for 20 s")
os.remove(probe)

# What is drawn first is the loading screen: wait for the screen after it
# (or, holding it, for its last step).
started = "start-up: held on the loading screen" if LOADING else "start-up: first screen ready"
for _ in range(60):
    if logged(started):
        break
    if not alive():
        fail("app exited during start-up")
    time.sleep(0.5)
else:
    fail("no first screen after the loading screen in 30 s")
time.sleep(2)
intro = intro_ms()
if intro is None:
    fail("no intro at start-up")

if LOADING:
    shot("01_loading")
    key("Escape")                # Ⓑ quits from the loading screen, named in its hints
    for _ in range(20):
        if logged("Exiting..."):
            break
        time.sleep(0.1)
    else:
        fail("Ⓑ did not quit from the loading screen")
    finish()

if QUIT_READING:
    if logged("installed game(s) read"):
        fail("the installed games were read before the app was closed: nothing left to stop")
    finish()
    # not reached

if QUIT_CHECKING:
    GAME = "0100DE0000060000"    # Pixel Parade, of megabytes there: read in several pieces
    time.sleep(4)
    key("Down", 2)               # the Catalogue
    key("Right")
    key("Down", 3)               # Pixel Parade
    key("Return")                # its page
    time.sleep(1)
    key("Return")                # the base game
    if not logged("Pixel Parade installed", 20):
        fail("the game was not installed")
    time.sleep(2)
    key("Escape")                # the rail
    key("Up")                    # the Library
    key("Right")
    key("Down")
    # The game installed: the most played of the console.s, so the first
    key("Return")                # its page
    if not logged(f"game page of the console's {GAME}", 5):
        fail("the page of the game installed was not opened")
    time.sleep(1.5)
    go_to("Check the files")
    key("Return")
    go_to("Check", "Right", 3)
    key("Return")
    if not logged(f"check of {GAME} starts", 5):
        fail("the check did not start")
    time.sleep(0.5)
    shot("01_checking")

    def left():
        if "check left at" not in journal_text():
            fail("the app was closed once the game was read whole: nothing left to stop")

    finish(left)
    # not reached

if KEPT_GAMES:
    SLOW_MS = int(env["PULKA_SIM_GAME_MS"])
    kept_file = os.path.join(run_dir, "pulka_data", "cache", "installed.json")

    def read_line():
        """The games read, those asked of the console, and how long it took, from the journal's line of the read's end."""
        for _ in range(120):
            m = re.search(r"(\d+) installed game\(s\) read, (\d+) fresh from ns, in (\d+) ms", journal_text())
            if m:
                return tuple(int(g) for g in m.groups())
            if not alive():
                fail("the app died while it read the installed games")
            time.sleep(0.5)
        fail("the installed games were not read in 60 s")

    # A first start: nothing kept, every game listed at once, each then asked of the console.
    if os.path.exists(kept_file):
        fail("installed.json is there before the first read ended")
    if not logged("on the console, 0 known from the last read", 15):
        fail("the first start did not say how many games it knew")
    if logged("installed game(s) read"):
        fail("the installed games were read before the Library was shown: the console is not slow enough")
    if not logged("the read of the games shown on a whole screen", 15):
        fail("nothing known of the games and a slow read: no screen says so")
    time.sleep(8)
    shot("00_first_start_screen")    # the covers as they are read, the share, the game being read
    key("Return")                # goes on to Pulka, the read with it
    if not logged("the read's screen left: asked", 5) or not logged("the read of the games shown on a card", 5):
        fail("the read's screen did not give way to the card")
    time.sleep(0.7)
    shot("00_first_start_card")      # Home, where the read is in the corner
    key("Down")                  # the Library
    time.sleep(1.5)
    shot("01_first_start_reading")   # every game there, the read said to go on
    games, fresh, took = read_line()
    if games < 3 or fresh != games or took < games * SLOW_MS:
        fail(f"first start: {games} games, {fresh} asked of the console, in {took} ms")
    time.sleep(1.5)
    shot("02_first_start_read")
    kept = read_json(kept_file)
    if kept.get("schema") != 1 or len(kept.get("games", {})) != games:
        fail(f"installed.json does not keep the {games} games: {kept}")
    icons = glob.glob(os.path.join(run_dir, "pulka_data", "cache", "installed", "*.jpg"))
    with_icon = sum(1 for g in kept["games"].values() if g.get("icon"))
    if len(icons) != with_icon:
        fail(f"{len(icons)} icons kept for {with_icon} games that have one")
    quit_app()
    check_journal_cost()

    # A second start: the same games, none asked of the console again.
    sessions = os.path.join(run_dir, "pulka_data", "logs", "sessions", "session_*.txt")
    earlier = len(glob.glob(sessions))
    time.sleep(1.1)              # a journal is named by its second: this start's is another one
    log = open(os.path.join(OUT, "app.log"), "w")
    proc = subprocess.Popen(cmd, cwd=run_dir, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
    if not logged("start-up: first screen ready", 30) or len(glob.glob(sessions)) == earlier:
        fail("no second start")
    if not logged(f"on the console, {games} known from the last read", 15):
        fail("the second start did not know the games the first one kept")
    again, fresh, took = read_line()
    if again != games or fresh != 0 or took >= SLOW_MS:
        fail(f"second start: {again} games, {fresh} asked of the console again, in {took} ms")
    time.sleep(2)
    key("Down")                  # the Library
    time.sleep(1.5)
    shot("03_second_start")
    finish()

if JOURNAL:
    time.sleep(4)                # the demo's pictures come
    key("Down", 6)               # Help and about
    key("Right")
    open_screen("Logs and reports")
    go_to("Level recorded")
    shot("01_logs_section")
    key("Return")
    shot("02_level_picker")      # Debug and Verbose offered: developer mode is on
    key("Escape")
    go_to("Open the app's journal", "Up")
    shot("03_logs_rotation")
    key("Return")
    if not logged("journal: "):
        time.sleep(2)
    if not logged("journal: ") or logged("journal: 0 of 0 lines"):
        fail("the journal screen shows no line")
    time.sleep(1)
    shot("04_journal_verbose")   # boreale-kit's screen: this start's lines, the newest at the bottom
    key("Right")                 # into the side panel
    go_to("Level shown", "Down", 15)
    key("Return")
    shot("05_journal_level_picker")
    key("Down", 2)
    key("Return")                # Info
    time.sleep(1)
    shot("06_journal_info")
    go_to("Module", "Down", 15)
    key("Return")
    shot("07_journal_module_picker")
    key("Escape")
    # The journal an earlier build exported, moved out of logs/exports/ at start-up.
    exports = os.path.join(run_dir, "pulka_data", "exports")
    if os.listdir(exports) != [OLD_EXPORT] or os.path.exists(old_exports):
        fail("the journal exported by an earlier build was not moved to exports/")
    settings = json.load(open(os.path.join(run_dir, "pulka_data", "config.json")))
    if os.path.exists(old_read) or settings.get("notices_read") != ["update:0123abcd"]:
        fail("what the bell had read was not carried over to config.json")
    # The developer mode of an earlier build, now every Boréale app's.
    shared = os.path.join(other_sd, "config", "boreale", "developer.json")
    if "dev_mode" in settings or not os.path.exists(shared) or json.load(open(shared)) != {"schema": 1, "on": True}:
        fail("the developer mode was not handed over to config/boreale/developer.json")
    go_to("Export what is shown", "Down", 15)
    key("Return")
    shot("08_journal_export_formats")   # CSV, JSON, XLSX, PDF: the kit's export
    key("Down", 3)
    key("Return")                       # PDF
    time.sleep(2)
    shot("09_journal_exported")
    made = [f for f in os.listdir(exports) if f != OLD_EXPORT]
    if len(made) != 1 or not made[0].endswith(".pdf") or open(os.path.join(exports, made[0]), "rb").read(5) != b"%PDF-":
        fail(f"the journal was not exported as a PDF in exports/: {made}")
    key("Escape")
    finish()

if TIPS:
    horizon = os.environ.get("SMOKE_LOOK", "horizon") == "horizon"
    time.sleep(3)                # the demo's pictures come
    if horizon:
        key("r", 2)              # the games of the servers
        time.sleep(1.2)
        key("x")
        key("r")                 # the downloads
    else:
        key("Down", 2)           # the Catalogue
        key("Right", 2)          # into it: the pills
        key("Down")              # the first game
        key("Return")
        time.sleep(1)
        key("Return")            # its base game
        time.sleep(1)
        key("Escape", 2)         # back to the Catalogue, then to the rail
        key("Down")              # Downloads
        key("Right")
    time.sleep(9)                # once enough of it has come to say what slows it
    shot("01_tip")
    if horizon:
        key("Left", 2)           # past "Its packages"
        shot("02_tip_focused")
        key("Return")            # what is behind it
    else:
        key("Return")            # its menu
        go_to("Base game")
        key("Return")
        go_to("Where the time goes")
        key("Return")
    time.sleep(0.5)
    shot("03_details")
    go_to("Hide these tips", "Left", 3)
    key("Return")
    end = time.time() + 5        # the choice is written after the press was taken in
    while read_json(os.path.join(run_dir, "pulka_data", "config.json")).get("download_tips") is not False:
        if time.time() > end:
            fail("the tips are still on once hidden")
        time.sleep(0.1)
    time.sleep(1)
    shot("04_hidden")
    finish()

if HORIZON:
    time.sleep(2.5)              # the demo's pictures come
    shot("01_home")              # the first game's own picture is the sky
    key("Right")
    shot("02_next_game")
    key("Down", 2)               # past the wishlist: for you
    shot("03_for_you")
    key("Up", 2)
    key("Return")                # A: its page
    time.sleep(1)
    shot("04_game")
    key("Down")                  # into what is to install
    key("Return")                # the first line left out
    shot("05_line_left_out")
    key("Return")
    key("Escape")
    key("r")                     # R: the games of the console
    time.sleep(1.2)
    shot("06_library")
    key("r")                     # those of the servers
    time.sleep(1.2)
    shot("07_catalogue")
    key("Right", 2)              # Frostline Tales: left alone, so two games are asked
    key("Down")
    key("x")                     # X: what this one lacks is asked for
    key("Right", 2)              # one more: something is still to come when they are paused
    key("x")
    shot("08_games_asked")
    key("r")                     # the downloads
    time.sleep(1.5)
    shot("09_downloads")
    # The last game asked, alone in the list by then. Paused while its package
    # is only being prepared, it would have measured nothing: wait for it to be
    # written.
    end = time.time() + 20
    while "install starts: " not in journal_text().partition("Paper Kingdoms started")[2]:
        if time.time() >= end:
            fail("the last download was not being written")
        time.sleep(0.1)
    key("x")                     # X: all paused
    time.sleep(1)
    shot("10_paused")
    key("Left")                  # its only package: where its time went
    key("Return")
    go_to("Where the time goes")
    key("Return")
    if not logged("action: where the time goes", 5):
        fail("where the time of a download goes was not opened")
    key("Escape")
    key("Escape")                # B: Home
    shot("11_back")
    key("p")                     # the rest, in a sheet
    shot("12_menu")
    key("Down", 3)               # Preferences, on its own screen
    key("Return")
    time.sleep(1)
    shot("13_preferences")
    open_screen("Sections shown")
    go_to("Library")             # hidden: its place leaves the top as Preferences closes
    key("Return")
    shot("13_sections_shown")
    key("Escape", 3)             # Sections shown, Preferences, then the sheet, which stayed under them
    if not logged("the places changed: the main screen made again", 5):
        fail("the Library's place is still at the top once hidden in Preferences")
    time.sleep(1.5)
    shot("14_library_hidden")
    key("p")
    key("Down", 3)
    key("Return")
    time.sleep(1)
    open_screen("Appearance")
    go_to("Appearance")
    key("Return")
    key("Up", 2)                 # its choices: Boréale, two above Horizon
    key("Return")
    time.sleep(2)                # every screen made again
    shot("15_sidebar")
    for needle in ("shore: list 'like'", "shore page shown:", "line 0 left out", "line 0 taken", "thing(s) to get of", "shore: pause all", "everything:"):
        if not logged(needle):
            fail(f"the log has no line for: {needle}")
    finish()

if GAME_PAGE:
    time.sleep(2.5)              # the demo's pictures come
    key("r")                     # the games of the console
    time.sleep(1.2)
    # The first, the most played: one with an update and an add-on to get
    key("Return")
    time.sleep(1.5)
    shot("01_to_update")
    if not logged("shore page says: Update 1.1.0 to install", 3):
        fail("the page does not say what the console lacks")
    key("Right")
    key("Return")
    if not logged("button 'play' pressed", 3) or not logged("started", 3):
        fail("the game is not started from its page")
    time.sleep(1)
    key("Left")
    key("Return")
    time.sleep(1)
    shot("02_coming")
    key("Return")                # what pauses it is where the button that asked for it was
    if not logged("its download paused", 3):
        fail("the download is not paused from the page")
    if not logged("run stopped: paused", 15):
        fail("the page does not follow the pause")
    time.sleep(0.6)
    shot("03_paused")
    key("Return")                # and what resumes it
    if not logged("its download resumed", 3):
        fail("the download is not resumed from the page")
    if not logged("shore page says: Up to date", 60):
        fail("the page does not say that everything came")
    time.sleep(1.5)
    shot("04_up_to_date")
    key("Return")                # Play, first now
    time.sleep(1)
    if journal_text().count("button 'play' pressed") != 2:
        fail("the first button of a game that has everything does not start it")
    key("r")                     # its whole page, as in Boréale
    time.sleep(1.5)
    shot("05_whole")
    if focused() != "Play":
        fail(f"the whole page opens on {focused()!r}, not on Play")
    finish()

# The "save_sync" scenario: the saves sent to the demo's server from Save copies: the yes that names it, the key made and
# its phrase written down, every save copied and sent encrypted, then nothing left to send.
if SAVE_SYNC:
    data_dir = os.path.join(run_dir, "pulka_data")
    book_file = os.path.join(data_dir, "saves", "sync.json")

    def type_group(text):
        key("Return")
        time.sleep(1)
        for c in text:
            key(c)
        key("Return")
        time.sleep(1)

    def lines_sent():
        with open(book_file, encoding="utf-8") as f:
            book = json.load(f)
        return [line for server in book.get("servers", {}).values() for line in server.get("lines", {}).values()]

    time.sleep(2.5)
    key("minus")                 # Preferences, on its own screen
    time.sleep(1)
    open_screen("Downloads")
    open_screen("Save copies")
    go_to("Send to a server")
    shot("01_save_copies")
    key("Return")
    time.sleep(1)
    key("Down")                  # Off, then the demo's server
    key("Return")
    time.sleep(1)
    shot("02_agree")
    key("Right")
    key("Return")
    time.sleep(3)
    words = save_key_phrase(data_dir)
    shot("03_phrase")
    key("Return")                # I have written it down
    time.sleep(1)
    for _ in range(3):           # a wrong one first: what it says names the group asked for
        type_group("2222")
        asked = re.findall(r"not group (\d+)", "\n".join(log_lines()) + journal_text())
        if not asked:
            fail("a wrong group of the phrase was not refused")
        key("Return")
        type_group(words[int(asked[-1]) - 1])
    if not logged("save(s) to send", 30) or not logged("sending over", 30):
        fail("the saves were not sent")
    time.sleep(2)
    shot("04_on")
    sent = lines_sent()
    if not sent or not all(line.get("base", "").startswith("s_new_") for line in sent):
        fail(f"what was sent is not noted: {sent}")
    go_to("Sync now")
    key("Return")
    time.sleep(4)
    shot("05_nothing_new")
    if len(lines_sent()) != len(sent):
        fail("a second sync changed what was sent")
    key("Return")
    time.sleep(1)
    shot("06_last")
    finish()

if SAVE_RESTORE:
    saves = os.path.join(run_dir, "pulka_data", "sim_console", "saves")
    switch2 = env.get("PULKA_SIM_KAIHEN") == "1"

    def played():
        return {p: open(p, "rb").read() for p in sorted(glob.glob(os.path.join(saves, "*", "*", "progress.sav")))}

    def game_actions(line):
        key("Return")            # from the Library: the first game's page
        time.sleep(1)
        key("Right", 2)          # "…": what can be done with it
        key("Return")
        time.sleep(0.5)
        go_to(line)
        key("Return")
        time.sleep(1.5)

    time.sleep(2.5)
    # A save for every game of the console: the first of the Library has none in the demo.
    user = os.path.dirname(os.path.dirname(next(iter(played()))))
    for meta in glob.glob(os.path.join(run_dir, "pulka_data", "sim_console", "meta", "*000-*.bin")):
        os.makedirs(os.path.join(user, os.path.basename(meta)[:16]), exist_ok=True)
        with open(os.path.join(user, os.path.basename(meta)[:16], "progress.sav"), "ab") as f:
            f.write(b"a save")
    key("r")                     # the games of the console
    time.sleep(1.2)
    before = played()
    game_actions("Back up the saves")
    shot("01_backed_up")
    key("Return")
    time.sleep(0.8)
    copies = glob.glob(os.path.join(run_dir, "pulka_data", "saves", "*", "*.zip"))
    if not copies:
        fail("no copy of the game's save was made")
    title = os.path.basename(os.path.dirname(copies[0])).lower()
    live = [p for p in before if os.path.basename(os.path.dirname(p)) == title]
    for p in live:
        open(p, "wb").write(b"played on since")
    game_actions("Restore a saved copy")
    if switch2:
        shot("02_refused_switch2")
        if not logged("restore refused: Switch 2", 5) or any(open(p, "rb").read() != b"played on since" for p in live):
            fail("a save was put back on a Switch 2")
        key("Return")
        finish()
    shot("02_pick")
    key("Return")                # the newest copy
    asked("Put back on this console", "03_ask")
    if not logged("restore done, previous save kept", 10):
        fail("the restore did not end")
    shot("04_restored")
    if any(open(p, "rb").read() != before[p] for p in live):
        fail("the save is not the copy's")
    if not glob.glob(os.path.join(run_dir, "pulka_data", "saves", "*", "before_restore_*.zip")):
        fail("the save replaced was not kept")
    key("Return")
    time.sleep(0.8)
    game_actions("Restore a saved copy")
    shot("05_pick_with_the_replaced_save")
    key("Escape")
    time.sleep(0.8)

    # Every save at once, from Preferences: a second time finds nothing new.
    def copy_names():
        return sorted(glob.glob(os.path.join(run_dir, "pulka_data", "saves", "*", "*.zip")))

    key("Escape")                # the sheet of what can be done with the game
    time.sleep(0.8)
    key("Escape")                # the game's page
    time.sleep(1)
    key("minus")                 # Preferences, on its own screen
    time.sleep(1)
    open_screen("Downloads")
    open_screen("Save copies")
    shot("06_save_copies")
    key("Return")                # Copy all saves now
    if not logged("copy of every save: ", 30):
        fail("the copy of every save did not end")
    time.sleep(1)
    shot("07_all_copied")
    made = copy_names()
    if len(made) <= len(copies):
        fail(f"no other game's save was copied: {made}")
    if not glob.glob(os.path.join(run_dir, "pulka_data", "saves", "*", "history.json")):
        fail("no history was written")
    key("Return")
    time.sleep(0.8)
    key("Return")
    time.sleep(2)
    shot("08_nothing_new")
    if copy_names() != made:
        fail("a save that had not changed was copied again")
    key("Return")
    time.sleep(0.8)
    go_to("Copies on the SD card")
    key("Return")
    time.sleep(0.8)
    shot("09_history")
    key("Escape")

    # What JKSV and Checkpoint left on the card: taken into the history, theirs left as they are, and
    # the one that names nobody said.
    game = os.path.basename(os.path.dirname(copies[0]))
    nickname = "Player"
    if os.path.exists(os.path.join(saves, "users.txt")):
        with open(os.path.join(saves, "users.txt")) as f:
            nickname = f.readline().strip()[33:]
    theirs = {}
    for rel in (f"JKSV/{game}/{nickname} - 2026-01-05_10-00-00/progress.sav",
                f"JKSV/{game}/before the last level/progress.sav",
                f"switch/Checkpoint/saves/0x{game} Game/20260107-090000 {nickname}/progress.sav"):
        path = os.path.join(run_dir, "pulka_data", "sd", rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        theirs[path] = rel.encode()
        with open(path, "wb") as f:
            f.write(theirs[path])
    time.sleep(0.8)
    go_to("Import JKSV and Checkpoint copies")
    key("Return")
    if not logged("import: 2 imported, 0 already there, 1 left out", 30):
        fail("the copies of JKSV and Checkpoint were not imported")
    time.sleep(1)
    shot("09b_imported")
    if any(open(p, "rb").read() != b for p, b in theirs.items()):
        fail("a file of JKSV or Checkpoint was changed")
    key("Return")
    time.sleep(0.8)
    go_to("Copies on the SD card", "Up")
    key("Return")
    time.sleep(0.8)
    # The games are listed by name: down to the one theirs went to.
    names = []
    for index in glob.glob(os.path.join(run_dir, "pulka_data", "saves", "*", "history.json")):
        with open(index) as f:
            names.append((json.load(f).get("game", ""), os.path.basename(os.path.dirname(index))))
    at = [title for _, title in sorted(names)].index(game)
    if at:
        key("Down", at)
    key("Return")
    time.sleep(0.8)
    shot("09c_their_copies")
    key("Escape")
    time.sleep(0.8)

    def cut_restore():
        # A restore cut partway: its note on the card and a half-written save. The next start asks,
        # and writes only once "put the save from before back" is picked.
        global proc
        game = os.path.dirname(copies[0])
        user_hex = os.path.basename(os.path.dirname(os.path.dirname(live[0])))
        note = os.path.join(game, "pending_" + os.path.basename(copies[0]).rsplit("_", 1)[1][:-4] + ".json")
        with open(note, "w") as f:
            json.dump({"schema": 1, "title_id": os.path.basename(game), "uid0": user_hex[:16], "uid1": user_hex[16:],
                       "kept": os.path.basename(copies[0]), "target_sha256": "0" * 64, "game": "Tidewater Post",
                       "date": "2026-01-02", "time": "03:04:05"}, f)
        for p in live:
            open(p, "wb").write(b"half writ")
        time.sleep(1.1)          # this start's journal is another one
        proc = subprocess.Popen(cmd, cwd=run_dir, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        if not logged("restore(s) were cut", 40) or not logged("cut restore of ", 20):
            fail("the restore that was cut was not seen at the next start")
        time.sleep(3)
        shot("10_cut_restore")
        if any(open(p, "rb").read() != b"half writ" for p in live):
            fail("a save was written before anything was picked")
        if focused() != "Later":
            fail(f"the question about the cut restore opens on {focused()!r}")
        go_to("Put it back", "Up", 2)
        key("Return")
        if not logged("restore done, previous save kept", 15):
            fail("the save from before was not put back")
        shot("11_put_back")
        if any(open(p, "rb").read() != before[p] for p in live) or os.path.exists(note):
            fail("the save from before is not back, or its note stayed")
        key("Return")
        quit_app()

    finish(cut_restore)

if EDITIONS:
    switch2 = env.get("PULKA_SIM_KAIHEN") == "1"
    EDITION = "Turbo Kart Grand Prix [0400DE00000F0001][v0].nup"   # the demo's one Switch 2 Edition, of a game the console has
    placed = os.path.join(run_dir, "pulka_data", "sd", "games", EDITION)

    def whole_page():
        key("r")                 # its whole page: every line of the game
        time.sleep(1.5)
        if focused() != "Install what is missing":
            fail(f"the whole page opens on {focused()!r}")

    time.sleep(2.5)              # the demo's pictures come
    if not logged("console: a Switch 2, everything is shown" if switch2 else "console: a Switch 1, what is made for a Switch 2 is left out", 3):
        fail("the journal does not say which console this is")
    key("r")                     # the games of the console
    time.sleep(1.2)
    key("Down")                  # Turbo Kart Grand Prix, the first of the second row
    key("Return")
    time.sleep(1.5)
    whole_page()
    if not switch2:
        # A Switch 1 cannot run the edition: the game's lines are the first Switch's alone.
        seen = []
        for _ in range(5):
            key("Down")
            seen.append(focused())
        shot("01_no_edition")
        if "Base game" not in seen or "Switch 2 Edition" in seen:
            fail(f"a Switch 1 is shown these lines: {seen}")
        if os.path.exists(placed):
            fail("a Switch 2 Edition was placed on a Switch 1")
        finish()
        sys.exit(0)
    go_to("Base game")
    key("Down")                  # the edition is the line after the first Switch game's
    if focused() != "Switch 2 Edition":
        fail(f"no line for the edition after the base game's (the focus on {focused()!r})")
    shot("01_edition_offered")
    key("Return")                # the one chosen: a `nup`, placed in Games for a Switch 2 launcher
    if not logged("Turbo Kart Grand Prix placed in Games", 30):
        fail("the edition chosen is not placed")
    if not os.path.exists(placed):
        fail(f"no {EDITION} in Games")
    time.sleep(1.5)
    whole_page()
    go_to("Switch 2 Edition")
    shot("02_edition_placed")
    finish()

if TWO_SERVERS:
    ORIGINS = {"https://demo.pulka.example/files/": "first ", "https://friends.pulka.example/files/": "second "}
    queue_file = os.path.join(run_dir, "pulka_data", "queue.json")

    def expect(game, files):
        """A game's packages asked, each by its server and its file: these, once each, and all installed."""
        got = []
        for _ in range(20):
            jobs = [j for j in (read_json(queue_file) if os.path.exists(queue_file) else {}).get("jobs", []) if j["game"] == game]
            got = sorted(ORIGINS[at] + j["url"][len(at):] for j in jobs for at in ORIGINS if j["url"].startswith(at))
            if got == files and all(j["state"] == "done" for j in jobs):
                return
            time.sleep(0.5)
        fail(f"{game}: {got} asked ({[j['state'] for j in jobs]}), not {files} installed")

    time.sleep(4)
    key("r")                     # the games of the console
    time.sleep(1.2)
    key("Right", 2)              # Moss & Mortar, third by play time: the first server has the game, the second its add-ons
    shot("01_library")
    key("x")                     # X: what it lacks
    expect("Moss & Mortar", ["second 0100DE0000051001.nsp", "second 0100DE0000051002.nsp"])
    key("r")                     # the games of the servers
    time.sleep(1.2)
    key("Down", 2)               # Pixel Parade: the same package on both
    key("x")
    expect("Pixel Parade", ["first 0100DE0000060000.nsp"])
    key("Down")                  # Starlight Garden: a part of it on each
    key("Right")
    shot("02_catalogue")
    key("Return")                # its page
    time.sleep(1)
    shot("03_game")
    key("Return")                # all of it
    expect("Starlight Garden", ["first 0100DE0000010000.nsp", "first 0100DE0000011001.nsp",
                                "second 0100DE0000010800_v131072.nsp", "second 0100DE0000011002.nsp"])
    key("Escape")
    key("r")                     # the downloads
    time.sleep(1)
    shot("04_downloads")
    key("l")                     # the Catalogue again: what its servers' pill offers
    time.sleep(1)
    key("Up", 6)
    key("Return")
    time.sleep(0.6)
    shot("05_servers")
    key("Down")                  # a row a server
    key("Return")
    time.sleep(1.2)
    shot("06_by_server")
    if read_json(os.path.join(run_dir, "pulka_data", "config.json")).get("catalogue_servers") != "each":
        fail("a row a server is not kept for the next run")
    key("Down")
    key("Left", 5)
    key("Right", 12)             # past the first server's covers: all of its games, for now
    time.sleep(0.5)
    shot("07_see_all")
    key("Return")
    time.sleep(1.2)
    shot("08_one_server")
    if not logged("one server's games looked at", 5):
        fail("See all did not show the server alone")
    if read_json(os.path.join(run_dir, "pulka_data", "config.json")).get("catalogue_servers") != "each":
        fail("a server looked at once took the place of the choice kept")
    key("Up", 6)
    key("Left", 5)
    key("Return")                # every one together again
    time.sleep(0.6)
    key("Return")
    time.sleep(1)
    key("Right", 3)              # the homebrew: the second server's own, and one both have
    key("Return")
    time.sleep(1.5)
    shot("09_homebrew")
    key("Left", 3)               # the pill of their origin
    key("Return")
    go_to("Friends' shelf")
    key("Return")
    time.sleep(1.5)
    key("Down", 2)
    key("Right")
    key("Return")
    time.sleep(1)
    shot("10_homebrew_of_the_second")
    key("Return")
    if not logged("org.example.tidebook", 5):
        fail("the second server's homebrew was not installed")
    time.sleep(1)
    kept = {h["id"]: h["server"] for h in read_json(os.path.join(run_dir, "pulka_data", "homebrew.json"))["installed"]}
    if not kept.get("org.example.tidebook", "").endswith("e2"):
        fail(f"the second server's homebrew is not kept as its own: {kept}")
    finish()

if MIRRORS:
    time.sleep(2)
    key("r", 2)                  # the Catalogue
    if not logged("server read: ", 20):
        fail("the server's games never came")
    time.sleep(1.2)
    shot("01_catalogue")
    key("x")                     # the first game: what it lacks
    key("r")                     # the downloads
    queue_file = os.path.join(run_dir, "pulka_data", "queue.json")
    job = {}
    for _ in range(60):
        jobs = (read_json(queue_file) if os.path.exists(queue_file) else {}).get("jobs", [])
        job = max(jobs, key=lambda j: j["size"], default={})
        if jobs and all(j["state"] in ("done", "failed") for j in jobs):
            break
        time.sleep(0.5)
    served = job.get("served", [])
    if job.get("state") != "done" or len(served) != 1 or not served[0].get("mirrors"):
        fail(f"{job.get('name')} is {job.get('state')!r}, given by {served}")
    time.sleep(1)
    shot("02_installed")
    key("Down")                  # the game, under what is done, then its first package
    key("Return")
    time.sleep(0.8)
    key("Return")
    time.sleep(0.8)
    shot("03_by_the_mirrors")    # its menu says how much
    key("Escape", 2)
    finish()

if WITHOUT_SERVER:
    time.sleep(2)
    key("r", 2)                  # the Catalogue
    if not logged("permit: ", 20):
        fail("no permit came with the catalogue")
    time.sleep(6)                # the server answers nothing any more
    key("x")                     # the first game: what it lacks
    key("r")                     # the downloads
    queue_file = os.path.join(run_dir, "pulka_data", "queue.json")
    job = {}
    for _ in range(80):
        jobs = (read_json(queue_file) if os.path.exists(queue_file) else {}).get("jobs", [])
        job = max(jobs, key=lambda j: j["size"], default={})
        if jobs and all(j["state"] in ("done", "failed") for j in jobs):
            break
        time.sleep(0.5)
    served = job.get("served", [])
    if job.get("state") != "done" or len(served) != 1 or served[0].get("mirrors", 0) < job["size"]:   # the headers read twice count in its bytes alone
        fail(f"{job.get('name')} is {job.get('state')!r}, given by {served}")
    time.sleep(1)
    shot("01_installed_without")
    key("l")                     # the Catalogue, read again
    time.sleep(1)
    key("Up", 6)
    key("Right", 9)              # past its pills: the last one, what else there is
    key("Return")
    time.sleep(0.6)
    go_to("Read again")
    key("Return")
    if not logged("a server does not answer: its games as last read", 20):
        fail("the games of the server that is away are not shown")
    time.sleep(1.5)
    shot("02_catalogue_as_last_read")
    key("Right")                 # into the pills: "All"
    key("Left")                  # beside the server's pill: what is said of it
    key("Return")
    time.sleep(1)
    if focused() != "Try again":
        fail(f"the sheet of a server that is away opens on {focused()!r}")
    shot("03_sheet")
    key("Escape")
    key("Escape")                # B: Home
    key("p")                     # the rest, in a sheet
    key("Down", 2)               # Connections, on its own screen
    key("Return")
    time.sleep(1)
    open_screen("When a server doesn't answer")
    shot("04_setting")
    finish()

if NEARBY:
    time.sleep(2)
    key("r", 2)                  # the Catalogue
    if not logged("permit: ", 20):
        fail("no permit came with the catalogue")
    key("x")                     # the first game: what it lacks
    key("r")                     # the downloads
    queue_file = os.path.join(run_dir, "pulka_data", "queue.json")
    for _ in range(80):
        jobs = (read_json(queue_file) if os.path.exists(queue_file) else {}).get("jobs", [])
        if jobs and all(j["state"] in ("done", "failed") for j in jobs):
            break
        time.sleep(0.5)
    if not jobs or any(j["state"] != "done" for j in jobs):
        fail(f"the packages are {[j.get('state') for j in jobs]}")
    given = os.path.join(run_dir, "pulka_data", "given")
    maps = [f for f in (os.listdir(given) if os.path.isdir(given) else []) if f.endswith(".json")]
    if not maps:
        fail("no map of an installed package was kept")
    if "give: games given" in journal_text():
        fail("something was given before its user said so")
    key("l")
    key("Escape")
    key("Escape")                # B: Home
    key("p")                     # the rest, in a sheet
    key("Down", 2)               # Connections, on its own screen
    key("Return")
    time.sleep(1)
    open_screen("When a server doesn't answer")
    shot("01_both_off")          # nothing taken, nothing given
    go_to("Take from consoles nearby")
    setting_help()
    time.sleep(0.8)
    shot("02_take_help")
    key("Escape")
    key("Return")                # on
    if not logged("take_nearby: false -> true", 5):
        fail("taking from the consoles nearby was not turned on")
    go_to("Give my installed games")
    setting_help()
    time.sleep(0.8)
    shot("03_give_help")
    key("Escape")
    key("Return")
    time.sleep(0.8)
    shot("04_to_whom")
    key("Down")                  # to this account's consoles
    key("Return")
    if not logged("give_games: 0 -> 1", 5):
        fail("giving was not turned on")
    if not logged("give: games given to this account's consoles", 10):
        fail("the console does not give its games")
    time.sleep(1.5)
    shot("05_ready")
    config = read_json(os.path.join(run_dir, "pulka_data", "config.json"))
    if config.get("give_games") != 1 or config.get("take_nearby") is not True:
        fail(f"the settings kept are {config.get('give_games')!r} and {config.get('take_nearby')!r}")
    go_to("Direct link, without a router")
    key("Return")                # on
    if not logged("direct_link: false -> true", 5):
        fail("the direct link was not turned on")
    go_to("Link two consoles")
    key("Return")
    if not logged("screen opened", 5):
        fail("the screen of the direct link did not open")
    time.sleep(1)
    shot("06_link_choose")
    key("Return")                # Give games
    if not logged("asked from the screen: open", 5):
        fail("no link was asked for")
    time.sleep(0.8)
    shot("07_link_waiting")
    if not logged("linked: role=open", 15):
        fail("the simulated console never came")
    time.sleep(1.5)
    shot("08_linked")
    key("Escape")                # B: asked before the link is closed
    time.sleep(0.8)
    key("Right")
    key("Return")
    if not logged("network back after", 20):
        fail("the console did not go back to its network")
    time.sleep(1.5)
    shot("09_link_closed")
    finish()

if SERVER_LOST:
    time.sleep(4)
    key("r", 2)                  # the Catalogue: the first server has not answered yet, the second's games are there
    time.sleep(1.2)
    shot("01_first_silent")
    if len(re.findall(r"server read: ", journal_text())) != 1:
        fail("the second server's games wait for the first one's")
    for _ in range(40):
        if len(re.findall(r"server read: ", journal_text())) == 2:
            break
        time.sleep(0.5)
    else:
        fail("the first server's games never came")
    time.sleep(1.2)
    shot("02_both_read")         # the cursor on the game it was on
    key("Down")                  # Pixel Parade: the same package on both, asked of the first
    key("Left")
    key("x")
    key("r")                     # the downloads
    if not logged("the rest from Friends' shelf", 30):
        fail("the first server gone, the download does not go on from the second")
    time.sleep(0.8)
    shot("03_goes_on")
    key("Left", 2)               # the line that says so, then why and who gave what
    key("Return")
    time.sleep(0.8)
    shot("04_who_gave_what")
    key("Escape")
    queue_file = os.path.join(run_dir, "pulka_data", "queue.json")
    job = {}
    for _ in range(60):
        job = next((j for j in (read_json(queue_file) if os.path.exists(queue_file) else {}).get("jobs", []) if j["game"] == "Pixel Parade"), {})
        if job.get("state") in ("done", "failed"):
            break
        time.sleep(0.5)
    served = {s["name"]: s["bytes"] for s in job.get("served", [])}
    if job.get("state") != "done" or len(served) != 2 or not all(served.values()):
        fail(f"Pixel Parade is {job.get('state')!r}, given by {served}")
    # At the byte where it stood: nothing read twice but the package's headers and what lists its contents
    if sum(served.values()) > job["size"] + 24576:
        fail(f"the download began again: {served} for {job['size']} bytes")
    time.sleep(1)
    shot("05_installed")
    finish()

if TWO_AT_ONCE:
    time.sleep(2)
    key("r", 2)                  # the Catalogue
    for _ in range(40):
        if len(re.findall(r"server read: ", journal_text())) == 2:
            break
        time.sleep(0.5)
    else:
        fail("the games of the two servers never came")
    time.sleep(1.2)
    key("Down", 2)               # Pixel Parade: the same package on both
    key("x")
    key("r")                     # the downloads
    if not logged(" at once", 30):
        fail("the second server gives no part of the package")
    time.sleep(0.8)
    shot("01_both_at_once")
    key("Left", 2)               # the line that says so, then what is behind it
    key("Return")
    time.sleep(0.8)
    shot("02_said_in_full")
    key("Escape")
    queue_file = os.path.join(run_dir, "pulka_data", "queue.json")
    job = {}
    for _ in range(80):
        job = next((j for j in (read_json(queue_file) if os.path.exists(queue_file) else {}).get("jobs", []) if j["game"] == "Pixel Parade"), {})
        if job.get("state") in ("done", "failed"):
            break
        time.sleep(0.5)
    served = {s["name"]: s["bytes"] for s in job.get("served", [])}
    if job.get("state") != "done" or len(served) != 2 or min(served.values()) < job["size"] / 5:
        fail(f"Pixel Parade is {job.get('state')!r}, given by {served}")
    if sum(served.values()) > job["size"] + 24576:
        fail(f"parts of the package came twice: {served} for {job['size']} bytes")
    time.sleep(1)
    shot("03_installed")
    key("Down")                  # the game, under what is done: its only package's menu
    key("Return")
    time.sleep(0.8)
    shot("04_who_gave_what")
    key("Escape")
    finish()

if LINKED:
    time.sleep(4)
    key("Down", 4)               # Connections
    key("Right")
    time.sleep(1)
    go_to("Linked apps")
    shot("01_connections")
    key("Return")
    time.sleep(1)
    shot("02_linked_apps")
    go_to(linked_apps_fixture.WAITING[1])
    key("Return")
    time.sleep(1)
    shot("03_asking")
    go_to("Allow")
    key("Return")                # PlayGuard's code first: entered at once in the simulator
    time.sleep(1.5)
    go_to("Allow", "Right", 3)    # then the question itself
    key("Return")
    time.sleep(1.5)
    grants = read_json(os.path.join(shared, "relay-grants.json"))
    if not linked_apps_fixture.allowed(shared, linked_apps_fixture.WAITING[0]) or not logged("PlayGuard's code: entered", 3):
        fail(f"allowing an app behind PlayGuard's code: {grants}")
    key("Escape")
    go_to(linked_apps_fixture.ALLOWED[1])
    key("Return")
    time.sleep(1)
    shot("04_allowed")
    key("Escape", 2)
    time.sleep(1)
    open_screen("Apps and companions")
    time.sleep(1.5)
    shot("05_works_with")
    finish()

if COMPANION:
    data_dir = os.path.join(run_dir, "pulka_data")

    def servers():
        return read_json(os.path.join(data_dir, "sd", "config", "boreale", "servers.json"))["servers"]

    def refused():
        path = os.path.join(data_dir, "sd", "config", "boreale", "companions.json")
        return [r["name"] for r in read_json(path).get("refused", [])] if os.path.exists(path) else []

    def connections():
        """From Home: Connections, on its own screen."""
        key("p")                 # the rest, in a sheet
        key("Down", 2)
        key("Return")
        time.sleep(1)

    time.sleep(4)
    key("p")                     # the rest, in a sheet: the notifications first
    key("Return")
    time.sleep(1)
    go_to("Also add Holiday house?")
    shot("01_bell")
    key("Return")
    time.sleep(1)
    shot("02_question")
    if focused() != "Later":
        fail(f"the question opens on {focused()!r}")
    go_to("Do not add", "Right", 2)
    key("Return")
    time.sleep(1)
    if refused() != ["Holiday house"] or len(servers()) != 1:
        fail(f"a no: {refused()} refused, {len(servers())} server(s)")
    key("Escape")
    connections()
    go_to("Lantern servers")
    key("Return")                # the servers' screen: the list, adding one, those not added
    time.sleep(1.5)
    shot("02b_servers")
    go_to("Servers not added")
    shot("03_not_added")
    key("Return")                # the one there is
    time.sleep(0.6)
    key("Return")
    time.sleep(1)
    go_to("Add", "Up", 2)
    key("Return")
    for _ in range(40):
        if len(servers()) == 2:
            break
        time.sleep(0.25)
    else:
        fail("the server was not added")
    time.sleep(1)
    shot("04_added")
    first, second = servers()
    if second.get("name") != "Holiday house" or second.get("named_by") != first["uid"] or refused():
        fail(f"the server added: {second}, {refused()} refused")
    key("Return")
    time.sleep(0.6)
    shot("05_connections")
    key("Escape", 3)             # the servers, Connections, then the sheet, which stayed under them
    key("r", 2)                  # the Catalogue
    time.sleep(2)
    key("Down", 2)               # Pixel Parade: the same package on both, asked of the first
    key("Left")
    key("x")
    key("r")                     # the downloads
    if not logged("the rest from Holiday house", 30):
        fail("the first server gone, the download does not go on from the one it named")
    time.sleep(0.8)
    shot("06_goes_on")
    queue_file = os.path.join(data_dir, "queue.json")
    job = {}
    for _ in range(60):
        job = next((j for j in read_json(queue_file).get("jobs", []) if j["game"] == "Pixel Parade"), {})
        if job.get("state") in ("done", "failed"):
            break
        time.sleep(0.5)
    if job.get("state") != "done" or len(job.get("served", [])) != 2:
        fail(f"Pixel Parade is {job.get('state')!r}, given by {job.get('served')}")
    finish()

if MAINTENANCE:
    time.sleep(5)
    key("r", 2)                  # the games of the servers
    time.sleep(1.2)
    shot("01_catalogue")
    key("x")                     # the first game's package: asked, its server closing meanwhile
    if not logged("held, its server is in maintenance", 10):
        fail("a package of the server in maintenance is not held")
    shot("02_asked")
    key("Up")
    key("Right")
    key("Return")
    time.sleep(1)
    if focused() != "Try again":
        fail(f"the sheet of a server in maintenance opens on {focused()!r}")
    shot("03_sheet")
    key("Return")                # asked at once: it still is
    if not logged("asked again by the person", 5):
        fail("the server in maintenance is not asked again")
    time.sleep(0.6)
    key("Left")                  # the server's button and its menu
    key("Return")
    time.sleep(1)
    if focused() != "Messages":
        fail(f"the server's menu opens on {focused()!r}")
    shot("04_server_menu")
    go_to("Save backups")
    key("Return")
    time.sleep(1.5)
    shot("05_saves")
    # The maintenance ends under this screen: the package leaves by itself,
    # the pills are made again, and the cursor finds the server's button.
    if not logged("the maintenance is over", 60):
        fail("the end of the maintenance is not seen")
    if not logged("installed", 30):
        fail("the package held does not install itself after the maintenance")
    time.sleep(2)
    key("Escape")
    time.sleep(1)
    shot("06_back")
    key("Return")
    time.sleep(1)
    if focused() != "Messages":
        fail(f"back from the save backups, the cursor is not on the server's button (A: {focused()!r})")
    key("Escape")
    time.sleep(0.6)
    key("r")
    time.sleep(1.2)
    shot("07_downloads")
    # Never told as a failure.
    if re.search(r" [EW] (?:download|install|pfs|lantern)", journal_text()):
        fail("the maintenance is written as a failure in the journal")
    finish()

if WAITING_LINE:
    time.sleep(5)
    key("r", 2)                  # the games of the servers
    time.sleep(1.2)
    key("x")                     # the first game's package: asked of a full server
    if not logged("this console waits for its turn", 10):
        fail("the full server does not have this console wait")
    time.sleep(1)
    shot("01_asked")
    key("r")
    time.sleep(1.2)
    shot("02_downloads")
    key("Left")                  # its packages: the server, the place and what it means
    key("Return")
    time.sleep(1)
    shot("03_packages")
    key("Escape")
    time.sleep(0.6)
    key("Right")
    key("Return")                # a pass is used only once confirmed
    time.sleep(1)
    shot("04_confirm")
    if focused() != "Cancel":
        fail(f"the pass is asked for with the focus on {focused()!r}")
    go_to("Go first", "Right")
    key("Return")
    time.sleep(2)
    shot("05_first")
    # A minute at most then, and it goes by itself.
    if not logged("this console's turn has come", 80):
        fail("the turn never comes")
    if not logged("installed", 30):
        fail("the package does not install itself once its turn has come")
    time.sleep(2)
    shot("06_installed")
    # Never told as a failure.
    if re.search(r" [EW] (?:download|install|pfs|lantern)", journal_text()):
        fail("the wait is written as a failure in the journal")
    finish()

if LINE_MIRRORS:
    time.sleep(5)
    key("r", 2)                  # the games of the servers
    time.sleep(1.2)
    key("x")                     # the first game's package: on no mirror, asked of a full server
    if not logged("this console waits for its turn", 10):
        fail("the full server does not have this console wait")
    key("Right")
    key("x")                     # the next one's: its server's mirrors have it
    if not logged("its server's mirrors have the file", 30):
        fail("the file the mirrors hold is not read while this console waits")
    if not logged("Fennec Fables installed", 60):
        fail("the package does not install from the mirrors")
    time.sleep(2)
    key("r")
    time.sleep(1.2)
    shot("01_downloads")         # one installed, the other still in the line
    if logged("this console's turn has come"):
        fail("the turn came before the mirrors gave the file")
    if re.search(r" [EW] (?:download|install|pfs|lantern)", journal_text()):
        fail("the wait is written as a failure in the journal")
    finish()

if SERVER_DOWN:
    time.sleep(2.5)
    shot("01_home")
    key("r")                     # the games of the console
    time.sleep(1.2)
    shot("02_library")
    key("Return")                # the first one's page
    time.sleep(1)
    shot("03_game")
    key("Right", 2)              # "…": what can be done with it
    key("Return")
    time.sleep(0.5)
    shot("04_game_more")
    if focused() != "Back up the saves":
        fail(f"a game's list of actions opens on {focused()!r}")
    key("Escape")
    key("r")                     # R: the whole page
    time.sleep(1.5)
    shot("05_whole_page")
    if focused() != "Play":
        fail(f"a game's whole page opens on {focused()!r}")
    key("Escape")
    key("Escape")
    key("r")                     # the games of the servers
    time.sleep(1.5)
    shot("06_catalogue")
    if not logged("server not read: transport"):
        fail("the journal does not say why the server was not read")
    key("r")                     # the downloads: none
    time.sleep(1)
    shot("07_downloads")
    finish()

if SOURCES:
    BIVOUAC = "https://bivouac.boreale.dev/api/1/source.json"
    MAKERS = "https://homebrew.example.org/source.json"
    data = os.path.join(run_dir, "pulka_data")

    def installed():
        return {(h.get("source", ""), h["id"]): h for h in read_json(os.path.join(data, "homebrew.json"))["installed"]}

    def as_announced(source, name):
        """The homebrew is in the book as this source's, its version's own file on the card."""
        end = time.time() + 10
        while (source, name) not in installed():
            if time.time() > end:
                fail(f"{name} is not kept as a homebrew of {source}: {sorted(installed())}")
            time.sleep(0.25)
        return installed()[(source, name)]

    def on_card(path):
        return os.path.join(data, "sd", path.lstrip("/"))

    time.sleep(3)                # the demo's pictures come
    key("r", 2)                  # the Catalogue
    time.sleep(1)
    key("Up")
    key("Right", 3)
    key("Return")                # its homebrew
    time.sleep(1.5)
    shot("01_homebrew")
    key("Left", 3)               # the pill of their origin
    key("Return")
    time.sleep(1)
    shot("02_origins")
    go_to("Add a source")
    key("Return")
    time.sleep(1)
    subprocess.run(["xdotool", "type", "--delay", "40", MAKERS.removeprefix("https://")], env=env, check=True)
    time.sleep(0.4)
    key("Return")
    time.sleep(0.5)
    if MAKERS in json.dumps(read_json(os.path.join(data, "sources.json"))):
        fail("the source was added before anybody agreed")
    asked("Add it", "03_not_checked")
    time.sleep(2)
    if [s["address"] for s in read_json(os.path.join(data, "sources.json"))["sources"]] != [BIVOUAC, MAKERS]:
        fail("the source added is not in sources.json after Bivouac")
    before = as_announced(BIVOUAC, "card-keeper")
    key("Down", 2)               # Card Keeper: an update
    key("Return")
    time.sleep(1)
    shot("04_page")
    key("Return")
    end = time.time() + 15
    while focused() != "OK":     # it says so once installed
        if time.time() > end:
            fail("nothing says that Card Keeper is updated")
        time.sleep(0.25)
    card = as_announced(BIVOUAC, "card-keeper")
    file = open(on_card(card["files"][0]), "rb").read()
    if card["version"] == before["version"] or hashlib.sha256(file).hexdigest() != card["sha256"]:
        fail(f"Card Keeper was not updated to the file its source announces: {card}")
    key("Return")                # it is installed
    key("Escape")
    time.sleep(1)
    key("Right", 3)              # from Card Keeper to Ribbon Menu: the console starts with it
    key("Return")
    time.sleep(1)
    key("Return")
    asked("Install anyway", "05_starts_with_it")
    time.sleep(1.5)
    shot("06_restart")
    menu = as_announced(BIVOUAC, "ribbon-menu")
    if not all(os.path.exists(on_card(f)) for f in menu["files"]):
        fail(f"a file of Ribbon Menu is not on the card: {menu}")
    key("Return")
    key("Escape")
    time.sleep(1)
    key("Left", 3)
    key("Down")                  # under Card Keeper, Night Shift: it may block the console
    time.sleep(1)
    shot("07_acts_on_the_system")
    key("Return")
    time.sleep(1)
    shot("08_what_to_know")
    key("Up")                    # the line that opens on the rest
    key("Return")
    time.sleep(1)
    shot("09_the_rest")
    key("Return")                # read
    key("Down")
    key("Return")
    time.sleep(1.5)
    shot("10_asked_by_holding")
    go_to("Install", "Right", 3)
    key("Return")                # pressed, not held
    time.sleep(1)
    if focused() != "Install" or (BIVOUAC, "night-shift") in installed():
        fail(f"what may block the console is not asked by holding (the focus on {focused()!r})")
    key("Escape")
    time.sleep(1)
    if (BIVOUAC, "night-shift") in installed():
        fail("Night Shift was installed after a Cancel")
    key("Escape")
    time.sleep(1)
    key("Up", 4)                 # the pill of the origin
    key("Left", 3)
    key("Return")
    go_to("The makers' club")
    key("Return")
    time.sleep(1.5)
    key("Down", 2)               # Paper Lamp, which Bivouac has too
    key("Return")
    time.sleep(1)
    key("Return")
    asked("Install", "11_nobody_looked")
    lamp = as_announced(MAKERS, "paper-lamp")
    time.sleep(1.5)
    key("Return")
    time.sleep(0.5)
    key("r")                     # its whole page
    time.sleep(1)
    shot("12_whole_page")
    go_to("Remove", "Down", 30)
    key("Return")
    asked("Remove", "13_removal")
    time.sleep(1.5)
    if (MAKERS, "paper-lamp") in installed() or any(os.path.exists(on_card(f)) for f in lamp["files"]):
        fail("Paper Lamp is still there once removed")
    shot("14_removed")
    finish()


if CAMP:
    data = os.path.join(run_dir, "pulka_data")
    phone_to = "http://127.0.0.1:" + env["PULKA_SIM_CAMP"]

    def from_phone(address):
        """What a phone's browser gets from the console: the answer's number and its page."""
        try:
            with urllib.request.build_opener(urllib.request.ProxyHandler({})).open(address, timeout=5) as said:
                return said.status, said.read().decode()
        except urllib.error.HTTPError as refused:
            return refused.code, refused.read().decode()
        except OSError as nobody:
            return 0, str(nobody)

    def installed():
        return {h["id"] for h in read_json(os.path.join(data, "homebrew.json"))["installed"]}

    def come(name):
        end = time.time() + 15
        while name not in installed():
            if time.time() > end:
                fail(f"{name} is not installed: {sorted(installed())}")
            time.sleep(0.25)

    def to_camp(way):
        go_to("My Bivouac camp")
        key("Return")
        time.sleep(1)
        shot("02_ways" if way.startswith("Send") else "04_ways_again")
        go_to(way)
        key("Return")
        time.sleep(1.5)

    time.sleep(3)                # the demo's pictures come
    key("r", 2)                  # the Catalogue
    time.sleep(1)
    key("Up")
    key("Right", 3)
    key("Return")                # its homebrew
    time.sleep(1.5)
    key("Left", 3)               # the pill of their origin
    key("Return")
    time.sleep(1)
    shot("01_origins")
    to_camp("Send to the phone")
    shot("03_to_the_phone")
    key("Escape")
    time.sleep(1)
    key("Return")                # the pill of their origin, which has the focus back
    time.sleep(1)
    if from_phone(phone_to + "?switch=tide-clock")[0]:
        fail("the console listens before anybody asked for it")
    to_camp("Receive from the phone")
    shot("05_waiting")
    status, page = from_phone(phone_to[:-1] + "x?switch=night-shift")
    if status != 404 or "Pulka" in page:
        fail(f"a wrong code is not refused without a word: {status} {page!r}")
    status, page = from_phone(phone_to + "?switch=tide-clock,night-shift,left-behind,card-keeper,open-quay&ps5=websrv")
    if status != 200 or "Camp received" not in page:
        fail(f"the camp was not taken: {status} {page!r}")
    time.sleep(2)
    shot("06_received")
    if from_phone(phone_to + "?switch=satchel")[0]:
        fail("the console still listens once a camp came")
    before = installed()
    key("x")                     # nothing is ticked: it says so
    time.sleep(1)
    if installed() != before:
        fail("something was installed that nobody ticked")
    shot("07_none_ticked")
    key("Return")                # it says so
    time.sleep(0.5)
    key("Down")                  # from Card Keeper to Night Shift: it may block the console
    key("Return")
    key("Down")                  # Tide Clock, which needs Ribbon Menu
    key("Return")
    shot("08_ticked")
    key("x")
    time.sleep(2)
    shot("09_asked")
    if focused() != "Cancel":
        fail(f"the question does not open on Cancel (the focus on {focused()!r})")
    go_to("Install everything", "Up", 3)
    key("Return")
    time.sleep(1.5)
    shot("10_asked_by_holding")
    if focused() != "Cancel" or installed() != before:
        fail(f"what may block the console is not asked by holding (the focus on {focused()!r})")
    go_to("Install", "Right", 3)
    key("Return", hold=2.6)      # held
    come("night-shift")          # held: where it writes is not asked a second time
    asked("Install anyway", "11_the_next_one")   # Ribbon Menu, which Tide Clock needs
    for name in ("ribbon-menu", "tide-clock"):
        come(name)
    time.sleep(1.5)
    shot("12_installed")
    key("Return")
    time.sleep(1)
    shot("13_already_there")
    finish()


def look_saved():
    """The look, the palette and the answer to the choice of a look, as config.json has them."""
    saved = read_json(config_file)
    values = saved.get("look_extra", {}).get("values", {})
    return values.get("kit/appearance"), saved.get("theme_file"), values.get("kit/look_ask")


def wait_look(look, palette):
    end = time.time() + 5
    while look_saved()[:2] != (look, palette):
        if time.time() > end:
            fail(f"not {look} with the palette {palette!r}: {look_saved()}")
        time.sleep(0.2)
    time.sleep(2)                # every screen made again


LANDSCAPE = "@res/themes/landscape/theme.theme"
if FIRSTLOOK:
    if not logged("looks offered, 'horizon' in use (a new install)", 5):
        fail("a new install was not asked for its look")
    shot("01_looks")             # Horizon first, with the focus
    key("Right")
    shot("02_boreale")
    key("Return")                # every screen made again, then Home
    wait_look("boreale", LANDSCAPE)
    if look_saved()[2] != "done":
        fail("the question is still to be asked")
    if not logged("path done, 1 step(s)", 5):
        fail("the first screens never ended: the next change of look would open them again")
    shot("03_boreale_home")
    key("Escape")                # out of Home: the rail
    key("Down", 5)               # Preferences
    key("Right")
    open_screen("Appearance")
    go_to("Appearance")
    key("Return")
    key("Down")                  # its choices: Horizon, one under Boréale
    key("Return")
    wait_look("horizon", "")     # its own landscape, never the palette's
    shot("04_horizon")
    go_to("Appearance")
    key("Return")
    key("Up")
    key("Return")
    wait_look("boreale", LANDSCAPE)
    shot("05_boreale_again")
    finish()

if EARLIERLOOK:
    if not logged("looks offered, 'boreale' in use (an update)", 5):
        fail("the settings of an earlier build were not asked for a look")
    if look_saved()[:2] not in ((None, OCEAN), ("boreale", OCEAN)):
        fail(f"the look was changed before anything was chosen: {look_saved()}")
    shot("01_looks")             # the one in use marked, Horizon new
    key("Return")                # Horizon
    wait_look("horizon", "")
    shot("02_horizon")

    def next_starts():
        """The same settings again, the look kept with B; then a start that asks nothing."""
        def start(name, asked):
            path = os.path.join(OUT, name + ".log")
            journals = os.path.join(run_dir, "pulka_data", "logs", "sessions", "session_*.txt")
            before = glob.glob(journals)
            with open(path, "w") as run_log:
                p = subprocess.Popen(cmd, cwd=run_dir, env=env, stdout=run_log, stderr=subprocess.STDOUT, start_new_session=True)

                def said(text, seconds):
                    end = time.time() + seconds
                    while time.time() < end:
                        for file in [path] + [f for f in glob.glob(journals) if f not in before]:
                            if text in open(file, encoding="utf-8", errors="replace").read():
                                return True
                        time.sleep(0.2)
                    return False
                try:
                    if not said("start-up: first screen ready", 30):
                        fail(f"{name}: no first screen")
                    if said("looks offered", 5) != asked:
                        fail(f"{name}: the look was {'not ' if asked else ''}asked")
                    if asked:
                        key("Escape")
                    time.sleep(1.5)
                    subprocess.run(IM + ["import", "-window", "root", os.path.join(OUT, name + ".png")], env=env)
                    if look_saved()[1:] != (OCEAN, "done"):
                        fail(f"{name}: the look and its colours were not kept: {look_saved()}")
                finally:
                    try:
                        os.killpg(p.pid, signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                    p.wait()
        open(config_file, "w").write(EARLIER)
        start("03_kept", True)
        start("04_not_asked", False)
    finish(next_starts)

if HIDDENTABS:
    time.sleep(3)                # the demo's pictures come
    shot("01_home")              # Home opened, not the hidden Library the start tab names
    key("Down")                  # Catalogue: Library is skipped
    key("Down", 3)               # Downloads, Connections, then Preferences: About is gone
    key("Right")
    open_screen("Sidebar")
    go_to("Library")
    shot("02_tabs_section")
    key("Return")                # Library shown again: it joins the rail at once
    time.sleep(1)
    shot("03_library_shown")
    go_to("Catalogue", "Down", 5)
    key("Return")                # Catalogue hidden
    time.sleep(1)
    shot("04_catalogue_hidden")
    sessions = glob.glob(os.path.join(run_dir, "pulka_data", "logs", "sessions", "session_*.txt"))
    journal = open(max(sessions), errors="replace").read() if sessions else ""
    for needle in ("sidebar tab 'library' shown", "sidebar tab 'catalogue' hidden"):
        if needle not in journal:
            fail(f"the journal has no line for: {needle}")
    finish()

if CLEARTEXT:
    shared = os.path.join(run_dir, "pulka_data", "sd", "config", "boreale")
    time.sleep(4)
    key("Down", 4)               # Connections
    key("Right")
    time.sleep(1)
    go_to("Lantern servers", "Up")
    key("Return")
    time.sleep(1.5)
    shot("00_servers")
    key("Down", 2)               # past the server's card and the search: the address typed
    key("Return")
    time.sleep(1)
    subprocess.run(["xdotool", "key", "ctrl+a"], env=env, check=True)
    for _ in range(12):
        key("BackSpace")
    subprocess.run(["xdotool", "type", "--delay", "40", "http://192.168.1.50:8080"], env=env, check=True)
    time.sleep(0.4)
    shot("01_address")
    key("Return")
    time.sleep(2)
    shot("02_server_question")
    if focused() != "Refuse":
        fail(f"the question about a server in http:// opens on {focused()!r}")
    key("Return")
    time.sleep(1)
    if "192.168.1.50" in open(os.path.join(shared, "servers.json"), errors="replace").read():
        fail("a server in http:// was kept though refused")
    key("Escape")
    time.sleep(1)
    open_screen("Home Assistant")
    go_to("Connection to the broker")
    key("Return")
    time.sleep(1)
    go_to("Secure connection (TLS)")
    key("Return")
    time.sleep(2)
    shot("03_broker_question")
    go_to("Always", "Right", 3)
    key("Return")
    time.sleep(1)
    shot("04_broker_accepted")
    conf = open(os.path.join(shared, "link.conf")).read()
    if "tls=0" not in conf:
        fail(f"the broker without TLS was not saved once accepted: {conf}")
    key("Escape")
    time.sleep(1)
    shot("05_reminder")
    finish()

if SWITCH2_AGENT:
    card = os.path.join(run_dir, "pulka_data", "sd", "kaihen", "plugins", "boreale-link")
    time.sleep(4)
    key("Down", 4)               # Connections
    key("Right")
    time.sleep(1)
    shot("00_connections")
    open_screen("Home Assistant")
    time.sleep(1)
    go_to("Boréale agent", "Up")
    shot("01_home_assistant")
    key("Return")
    time.sleep(1)
    shot("02_agent")
    go_to("Install")
    key("Return")
    time.sleep(1)
    if not os.path.exists(os.path.join(card, "boreale-link.nso")) or os.path.exists(os.path.join(card, "flags", "manual.flag")):
        fail("the plugin is not on the card, to be started by kaiHEN (no flags/manual.flag)")
    shot("03_installed")
    go_to("Start")
    key("Return")
    time.sleep(1)
    shot("04_start_question")
    go_to("Start", "Right", 3)
    key("Return")
    time.sleep(2)
    shot("05_running")
    go_to("Stop")
    finish()

if FOLDERS:
    time.sleep(4)
    if os.path.exists(os.path.join(run_dir, "pulka_flat")):
        fail("the folder of before is still there")
    moved = json.load(open(os.path.join(run_dir, "pulka_data", "config.json")))
    if moved.get("theme_file") != "./pulka_data/themes/mine/theme.theme":
        fail(f"the theme chosen still names the folder of before: {moved.get('theme_file')!r}")
    shot("00_moved")
    key("Down", 4)               # Connections
    key("Right")
    time.sleep(1)
    go_to("Components")
    key("Return")
    time.sleep(1)
    go_to("Boréale agent", "Up")
    key("Return")
    time.sleep(1)
    shot("01_agent")
    go_to("Update")
    key("Return")
    time.sleep(1)
    shot("02_playguard_first")
    if not logged("PlayGuard has not moved its files yet", 5):
        fail("the agent is changed while PlayGuard's files are where they were")
    card = os.path.join(run_dir, "pulka_data", "sd", "atmosphere", "contents", agent_tid, "exefs.nsp")
    if open(card).read() != "OLD":
        fail("the agent on the card was replaced")
    finish()

if CONSOLE:
    switch2 = env.get("PULKA_SIM_KAIHEN") == "1"
    lamp = os.path.join(run_dir, "pulka_data", "sd", "switch", "org.example.lamplight")

    def open_unsuited():
        key("Return")
        time.sleep(1)
        key("Return")            # Install: asked before anything is downloaded
        time.sleep(2)
        if focused() != "Install that version":
            fail(f"the version for this console is not offered first (the focus on {focused()!r})")

    time.sleep(4)
    key("Down", 2)               # the Catalogue
    key("Right", 2)              # the pill that switches games and homebrew
    key("Return")
    key("Down")                  # Homebrew
    key("Return")
    time.sleep(2)
    homebrew_of("Demo shelf")    # Bivouac's own come beside a server's
    key("Down", 2)               # Lamplight for Switch 1, the one for Switch 2 beside it
    # A Switch 2 shows the Switch 1 one apart, under its own heading, below the other
    if switch2:
        key("Down")
    shot("01_versions")          # a Switch 1 is listed its own alone
    if switch2:
        open_unsuited()
        shot("02_other_console")
        go_to("Cancel", "Right", 3)
        key("Return")
        time.sleep(1)
        if os.path.exists(lamp + "-switch2"):
            fail("a homebrew was installed after a Cancel")
        open_unsuited()
        key("Return")            # the right one
        time.sleep(2)
    else:
        key("Return")
        time.sleep(1)
        key("Return")            # Update
        time.sleep(2)
    if not switch2:
        # It needs a newer firmware than this console's: said first, the focus on Cancel
        if focused() != "Cancel":
            fail(f"the firmware warning is not asked (the focus on {focused()!r})")
        shot("03_firmware")
        go_to("Install anyway", "Right", 3)
        key("Return")
        time.sleep(2)
    # The other console has it, so it asks
    if focused() != "Refuse":
        fail(f"the right version did not start to install (the focus on {focused()!r})")
    key("Return")
    time.sleep(2)
    shot("05_installed")
    if os.path.exists(lamp + "-switch2") != switch2:
        fail("the version installed is not the one for this console")
    finish()

# The "signin" scenario: the server closed this console's session; signed in
# again by the code, signed out from its account there, then in again with an
# invitation.
if SIGNIN:
    servers_path = os.path.join(run_dir, "pulka_data", "sd", "config", "boreale", "servers.json")

    def signed_in():
        return bool(read_json(servers_path)["servers"][0].get("uid"))

    time.sleep(3)                # Home reads the server
    if focused() != "Cancel":
        fail(f"a closed session did not ask to sign in again (the focus on {focused()!r})")
    shot("01_session_closed")
    key("Right")
    key("Return")
    time.sleep(0.4)
    shot("02_code")              # the code, before the second question approves it
    time.sleep(6)                # approved, and the screen closed by itself
    key("Down", 2)               # the Catalogue
    key("Right")
    key("Return")                # the server's sheet
    server_page()
    go_to("My account")
    shot("03_signed_in")
    key("Return")                # the account on the server
    time.sleep(1)
    shot("04_account")
    key("Down", 4)               # Sign out, the last of its actions
    key("Return")
    shot("05_sign_out")
    key("Right")
    key("Return")
    time.sleep(4)                # the server's page reads it again, the focus still on "My account"
    if signed_in():
        fail("signed out, the server still has a uid in servers.json")
    shot("05b_signed_out")
    key("Return")                # sign in again from that line, with an invitation
    time.sleep(1.5)
    key("Return")
    time.sleep(2)                # the keyboard over the sign-in screen
    subprocess.run(["xdotool", "type", "--delay", "40", "MZ7Q-4KHP-XW2N-8TRD"], env=env)
    shot("06_invitation")
    if signed_in():
        fail("signed in before the invitation was sent")
    key("Return")
    time.sleep(1)
    shot("07_approved")
    time.sleep(4)
    if not signed_in():
        fail("the invitation did not sign this console in")
    for path in [os.path.join(OUT, "app.log")] + glob.glob(os.path.join(run_dir, "pulka_data", "logs", "**", "*"), recursive=True):
        if os.path.isfile(path) and "MZ7Q" in open(path, errors="replace").read().upper():
            fail("the invitation code is in " + os.path.basename(path))
    finish()

# The "signin_catalogue" scenario: the tab and the start (action/insights) both read the server. Signed in from the first
# question, nothing is asked again.
if SIGNIN_CATALOGUE:
    def questions():
        return journal_text().count("asking to sign in")

    time.sleep(3)                # the Catalogue reads the server, and the start after it
    if focused() != "Cancel":
        fail(f"no question to sign in (the focus on {focused()!r})")
    shot("01_question")
    key("Right")
    key("Return")
    time.sleep(7)                # approved, and the screen closed by itself
    shot("02_games")
    if focused() == "Cancel":
        fail("signed in, the console is asked to sign in again")
    if questions() != 1:
        fail(f"asked to sign in {questions()} times, not once")
    if not logged("server read: "):
        fail("signed in, the server was not read")
    finish()

# The "signin_declined" scenario: declined in the Catalogue, the sign-in is not asked again by the Library, which only
# compares its games with the server's; the Catalogue, opened again, asks.
if SIGNIN_DECLINED:
    def questions():
        return journal_text().count("asking to sign in")

    time.sleep(3)
    if focused() != "Cancel":
        fail(f"no question to sign in (the focus on {focused()!r})")
    key("Return")                # Cancel
    time.sleep(2)                # the start reads the server, should it not have been
    if questions() != 1:
        fail(f"declined, asked to sign in {questions()} times, not once")
    key("Escape")                # the sidebar
    key("Up")                    # the Library
    time.sleep(3)
    shot("01_library")
    if questions() != 1:
        fail(f"declined, the Library asked to sign in again ({questions()} questions)")
    if not logged("declined before: not asked again"):
        fail("the Library did not read the server")
    key("Down")                  # the Catalogue
    time.sleep(3)
    shot("02_catalogue")
    if focused() != "Cancel" or questions() != 2:
        fail(f"the Catalogue did not ask to sign in ({questions()} questions)")
    finish()

# The "account" scenario: signed in before Pulka asked for the account. The
# bell offers to sign in again; nothing asks for it otherwise.
# The "suspended" scenario: a server that says why and until when it suspended
# this console (PULKA_SIM_SUSPENDED=reason): the Catalogue says so, the server's
# page gives the reason and the date, and its messages stay open.
if SUSPENDED:
    time.sleep(3)                # Home reads the server, which says the access is suspended
    key("Down", 2)               # the Catalogue
    key("Right")
    shot("01_catalogue")
    key("Return")                # the server's sheet
    time.sleep(1)
    server_page()
    time.sleep(1.5)
    shot("02_server_page")
    key("Escape")
    time.sleep(1)
    key("Return")
    go_to("Messages", "Up", 5)
    key("Return")
    time.sleep(2)
    shot("03_messages")
    if not logged("message(s)", 5):
        fail("the messages of a suspended access were not read")
    key("Escape")
    time.sleep(1)
    finish()

if ACCOUNT:
    servers_path = os.path.join(run_dir, "pulka_data", "sd", "config", "boreale", "servers.json")

    def asked():
        return read_json(servers_path)["servers"][0].get("asked", [])

    time.sleep(3)                # Home reads the server
    if focused() in ("Cancel", "Sign in again"):
        fail("an access that still works was asked to sign in again")
    key("Down", 2)               # the Catalogue
    key("Right")
    key("Return")                # the server's sheet
    go_to("My account")
    shot("01_server_sheet")
    key("Return")
    time.sleep(1)
    shot("02_limited")           # what this access may read, and signing in again for the rest
    key("Escape")
    line = "Sign in to Demo shelf again to see your account there"
    key("Escape")                # the rail: on the Catalogue itself, Ⓨ searches
    key("y")                     # the bell
    go_to(line)
    shot("03_bell")
    key("Return")
    time.sleep(7)                # approved, and the screen closed by itself
    if "account" not in asked():
        fail(f"signed in again, servers.json does not say the account was asked for ({asked()})")
    shot("04_signed_in_again")   # back on the Catalogue
    key("Right")
    key("Return")
    go_to("My account")
    key("Return")
    time.sleep(1)
    shot("05_account")
    key("Return")                # Synchronise, the first action: the catalogue and messages read again, what is due sent
    if not logged("synchronised: app's part true, all true", 20):
        fail("Synchronise did not end well")
    time.sleep(1)
    shot("05b_synchronised")
    key("Escape")
    key("Return")
    server_page()
    go_to("About this server")
    key("Return")
    time.sleep(1)
    shot("06_server")
    finish()

# The "messages" scenario: one not read, from the bell; an answer to it, one
# removed, and the account's line in Connections.
if MESSAGES:
    line = "Messages to read on Demo shelf"
    time.sleep(3)                # Home reads the server
    key("y")                     # the bell
    go_to(line)
    shot("01_bell")
    key("Return")
    time.sleep(1.5)
    shot("02_messages")
    key("Return")                # it opens on the line to write one
    time.sleep(0.5)
    subprocess.run(["xdotool", "type", "--delay", "40", "It works now, thank you"], env=env)
    key("Return")
    time.sleep(1.5)
    shot("03_sent")
    if "message sent" not in journal_text():
        fail("the message was not sent")
    key("Up")
    key("x")                     # the one just written, taken out of this view
    shot("04_remove")
    key("Right")
    key("Return")
    time.sleep(1)
    key("Up", 2)
    shot("05_important")
    key("Escape")
    time.sleep(1)
    key("y")
    if line in journal_text().split("message sent")[-1]:
        fail("read, the messages are still on the bell")
    shot("06_bell_read")
    key("Escape")
    key("Down", 4)               # Connections
    key("Right")
    go_to("My account")
    shot("07_preferences")
    key("Return")
    time.sleep(1.5)
    shot("08_account")

    def next_starts():
        """Messages with more than a text (PULKA_SIM_MESSAGES=rich): the banner on Home and what its button opens, the
        poster once this server is allowed it, an answer and its game."""
        data_dir = os.path.join(run_dir, "pulka_data")
        settings_file = os.path.join(data_dir, "sd", "config", "boreale", "messages.json")
        uid = read_json(os.path.join(data_dir, "sd", "config", "boreale", "servers.json"))["servers"][0]["uid"]

        def told():
            if not os.path.exists(settings_file):
                return []
            return [m for s in read_json(settings_file).get("servers", {}).values() for m in s.get("told", [])]

        def start(name, most, then, wait="message(s): poster", **more):
            os.makedirs(os.path.dirname(settings_file), exist_ok=True)
            json.dump({"schema": 1, "servers": {uid: {"most": most}}}, open(settings_file, "w", encoding="utf-8"))
            with open(os.path.join(OUT, name + ".log"), "w") as run_log:
                p = subprocess.Popen(cmd, cwd=run_dir, env=dict(env, PULKA_SIM_MESSAGES="rich", **more), stdout=run_log,
                                     stderr=subprocess.STDOUT, start_new_session=True)
                end = time.time() + 30
                while p.poll() is None and time.time() < end and wait not in journal_text():
                    time.sleep(0.5)
                time.sleep(3)
                picture(name)
                then()
                os.killpg(p.pid, signal.SIGTERM)
                p.wait()

        def picture(name):
            subprocess.run(IM + ["import", "-window", "root", os.path.join(OUT, name + ".png")], env=env)

        def said(text, what):
            if text not in journal_text():
                fail(what)

        def banner():
            key("Right")
            key("Return")            # See
            time.sleep(2)
            picture("10_banner_read")

        def poster():
            key("Down", 2)
            key("Return")            # I will be there
            time.sleep(1)
            key("Right")             # the question starts on Cancel
            key("Return")
            time.sleep(2)
            picture("12_poster_answered")
            said("a message's question answered: true", "the poster's question was not answered")
            key("Up", 2)
            key("Return")            # Get Tiny Harbour
            time.sleep(4)
            picture("13_poster_game")
            said("a message's button pressed", "the poster's button did nothing")
            said("game page opened: 0100DE0000040000", "the poster's button did not open the game's page")

        def no_thanks():
            key("Right")
            key("Down")              # No thanks
            key("Return")
            time.sleep(1.5)
            said("sharing answered: []", "the refusal was not kept")

        # This server can be told which messages were seen: asked first, once, and the others come at the next start.
        start("08_seen_asked", "banner", no_thanks, wait="sharing asked: [seen]")
        start("09_banner", "banner", banner)
        if not told():
            fail("the banner was not noted as shown")
        start("11_poster", "poster", poster)

    finish(next_starts)

# The "server_backup" scenario: signed in from before the encrypted backups were asked for. The bell says it, signing in
# again from there; then the agreement, the phrase written down and checked, a backup sent (encrypted: what the server got
# names nothing), a setting and the wishlist changed, all of it back from the backup, then everything stopped. The next
# starts: the backup of the day sent, then refused by a server that takes no new ones.
if SERVER_BACKUP:
    data_dir = os.path.join(run_dir, "pulka_data")
    shelf_dir = os.path.join(data_dir, "sim_lantern")

    def phrase():
        return save_key_phrase(data_dir)

    def kept():
        return sorted(n for n in os.listdir(shelf_dir) if n.endswith(".bak")) if os.path.isdir(shelf_dir) else []

    def data(name):
        return open(os.path.join(data_dir, name), encoding="utf-8").read()

    time.sleep(3)                # Home reads the server
    key("y")                     # the bell
    go_to("Sign in to Demo shelf again to back up Pulka there")
    shot("01_bell")
    key("Escape")
    key("Down", 4)               # Connections
    key("Right")
    go_to("Encrypted backups")
    shot("02_preferences")
    key("Return")
    time.sleep(1.5)
    shot("03_sign_in_again")
    key("Return")
    time.sleep(7)                # approved, and the screen closed by itself
    shot("04_no_backup")
    key("Return")                # Back up now
    time.sleep(1)
    shot("05_agree")
    key("Right")
    key("Return")
    time.sleep(1.5)
    words = phrase()
    shot("06_phrase")
    key("Return")                # I have written it down
    time.sleep(1)
    shot("07_check")

    def type_group(text):
        key("Return")
        time.sleep(1)
        for c in text:
            key(c)
        key("Return")
        time.sleep(1)

    for _ in range(3):           # a wrong one first: what it says names the group asked for
        type_group("2222")
        asked = re.findall(r"not group (\d+)", "\n".join(log_lines()) + journal_text())
        if not asked:
            fail("a wrong group of the phrase was not refused")
        key("Return")
        type_group(words[int(asked[-1]) - 1])
    time.sleep(3)
    shot("08_sent")
    if len(kept()) != 1:
        fail(f"not one backup on the server: {kept()}")
    wished = data("wishlist.txt")    # the demo's, which the backup keeps
    with open(os.path.join(shelf_dir, kept()[0]), "rb") as f:
        sent = f.read()
    # What the server got: the encrypted container, naming nothing of what it holds.
    for word in (b"PK\x03\x04", b"manifest.json", b"settings.json", b"wishlist", wished.split()[1].encode()):
        if word in sent:
            fail(f"the backup on the server can be read: it holds {word!r}")
    agreed = json.loads(data("backups.json"))
    if not agreed.get("server") or not agreed.get("sent") or not agreed.get("print"):
        fail(f"the backup sent was not noted: {agreed}")
    # A setting and the wishlist changed since.
    key("Escape")
    time.sleep(1)
    key("Left")                  # the rail
    key("Down")                  # Preferences
    key("Right")
    open_screen("Downloads")
    open_screen("Save copies")
    go_to("Copy the saves before an update")
    key("Return")
    key("Escape", 2)             # Save copies, then Downloads
    key("Left")
    key("Up", 3)                 # the Catalogue
    key("Right")
    key("Down")
    key("Return")                # the page of a game the console does not have
    time.sleep(1)
    key("x")                     # wished for too
    time.sleep(1)
    if json.loads(data("config.json"))["saves_before_update"] or data("wishlist.txt") == wished:
        fail(f"nothing changed before the restore: {wished!r}")
    key("Escape", 2)
    key("Down", 2)               # Connections
    key("Right")
    go_to("Encrypted backups")
    shot("09_last")
    key("Return")
    time.sleep(1.5)
    key("Down", 3)
    key("Left")                  # the backup
    key("Return")
    time.sleep(1)
    shot("10_the_backup")
    key("Down")                  # See what it holds
    key("Return")
    time.sleep(1.5)
    shot("10b_holds")
    key("Return")                # OK: the screen is made again, the focus on its first action
    time.sleep(0.6)
    key("Down", 3)
    key("Left")                  # the backup again
    key("Return")
    time.sleep(1)
    key("Return")                # Restore this backup
    time.sleep(1)
    shot("11_restore_ask")
    key("Right")
    key("Return")
    time.sleep(3)
    shot("12_restored")
    if data("wishlist.txt") != wished or not json.loads(data("config.json"))["saves_before_update"]:
        fail(f"the backup did not come back: {data('wishlist.txt')!r}")
    # The settings left out: the next backup holds the wishlist alone (the demo puts no game away), and restoring it
    # leaves the settings here as they are.
    key("Down")                  # What my backups hold
    key("Return")
    time.sleep(1.5)
    key("Left")                  # the boxes
    key("Up", 3)                 # the settings
    key("Return")
    time.sleep(0.6)
    shot("12b_parts")
    key("Right")
    key("Return")                # Save
    time.sleep(2)
    key("Up", 3)                 # Back up now
    shot("12b2_saved")
    key("Return")
    time.sleep(5)
    shot("12c_without_settings")
    if len(kept()) != 2:
        fail(f"the backup without the settings was not sent: {kept()}")
    if json.loads(data("backups.json")).get("left_out") != ["settings"]:
        fail(f"the choice was not kept: {data('backups.json')}")
    key("Down", 3)
    key("Left")
    key("Down")                  # the one just sent, under the first: both are of the demo's same minute
    key("Return")
    time.sleep(1)
    key("Return")                # Restore this backup
    time.sleep(1)
    key("Right")
    key("Return")
    time.sleep(3)
    shot("12d_part_restored")
    if "restored: 0 setting(s) changed, lists put back: yes wished for, no put away" not in "\n".join(log_lines()) + journal_text():
        fail("the backup without the settings was not put back as such")
    # As the next starts find them, put back once this run is over.
    signed = data("backups.json")
    key("Down", 3)               # Stop the backups
    key("Return")
    time.sleep(1)
    shot("13_stop")
    key("Return")                # those on the server are kept
    time.sleep(3)
    shot("14_stopped")
    if json.loads(data("backups.json")).get("server"):
        fail("the backups are still agreed to after Stop")
    if len(kept()) != 2:
        fail("Stop erased the backups it was to keep")

    def next_starts():
        """The backup of the day: sent at the next start once a day has gone by and something changed, then
        refused by a server that takes no new ones, which the bell says."""
        def start(mode, name, done):
            choice = json.loads(signed)
            choice.update(sent=choice["sent"] - 2 * 86400, print="another")
            json.dump(choice, open(os.path.join(data_dir, "backups.json"), "w", encoding="utf-8"))
            with open(os.path.join(OUT, name + ".log"), "w") as run_log:
                p = subprocess.Popen(cmd, cwd=run_dir, env=dict(env, PULKA_SIM_BACKUPS=mode), stdout=run_log,
                                     stderr=subprocess.STDOUT, start_new_session=True)
                end = time.time() + 30
                while p.poll() is None and time.time() < end and not done():
                    time.sleep(0.5)
                time.sleep(3)
                if mode == "closed":
                    key("y")
                    time.sleep(1)
                subprocess.run(IM + ["import", "-window", "root", os.path.join(OUT, name + ".png")], env=env)
                os.killpg(p.pid, signal.SIGTERM)
                p.wait()

        start("open", "15_next_day", lambda: len(kept()) == 3)
        if len(kept()) != 3:
            fail("no backup of the day at the next start")
        start("closed", "16_closed", lambda: "of the day: closed" in journal_text())
        if len(kept()) != 3:
            fail("a server that takes no new backup got one")
        if "of the day: closed" not in journal_text():
            fail("the backup the server refused is not in the journal")

    finish(next_starts)

# The "sent_games" scenario: three games sent to this console from its server. What the bell and Home say, one refused, one
# downloaded to the end, the last taken by itself once it is so chosen, and what the server knows of each. The next starts:
# no room, an account with an age limit, an access from before Pulka could receive any.
if SENT_GAMES:
    data_dir = os.path.join(run_dir, "pulka_data")

    def told():
        """What the server was told: {"accept": …, "states": {name: "state reason"}}."""
        path = os.path.join(data_dir, "sim_lantern", "pickups.json")
        return read_json(path) if os.path.exists(path) else {"accept": "", "states": {}}

    def wait_told(what, test, most=30):
        end = time.time() + most
        while not test(told()):
            if time.time() > end:
                fail(f"{what}: the server has {told()!r}")
            time.sleep(0.25)

    wait_told("the console's choice", lambda t: t["accept"] == "ask")
    time.sleep(3)                # the catalogue read
    shot("01_home")
    key("Return")                # the first of Home's first list
    time.sleep(1.5)
    shot("02_sent")
    wait_told("the games seen", lambda t: set(t["states"].values()) == {"seen"})
    key("Right")                 # the first one's "No thanks"
    key("Return")
    wait_told("one refused", lambda t: t["states"]["Frostline Tales"] == "declined")
    time.sleep(0.5)
    key("Return")                # the next one's "Download"
    time.sleep(0.4)
    shot("03_downloading")
    wait_told("one downloaded", lambda t: t["states"]["Starhop Voyage"] == "installed")
    if told()["states"]["The Quiet Lighthouse"] != "seen":
        fail("a game nobody answered was not left alone")
    go_to("Demo shelf")          # what is chosen for the server
    key("Return")
    time.sleep(0.5)
    shot("04_choice")
    key("Down")
    key("Return")
    wait_told("the last one, at once", lambda t: t["accept"] == "auto" and t["states"]["The Quiet Lighthouse"] == "installed")
    time.sleep(1)
    shot("05_none")

    def next_starts():
        """The same in the Boréale look, where the bell is a key away."""
        config = read_json(os.path.join(data_dir, "config.json"))
        config["look_extra"]["values"]["kit/appearance"] = "boreale"
        json.dump(config, open(os.path.join(data_dir, "config.json"), "w", encoding="utf-8"))

        def start(name, looks, **more):
            for f in ("sent_games.json", "sim_lantern/pickups.json"):
                if os.path.exists(os.path.join(data_dir, f)):
                    os.remove(os.path.join(data_dir, f))
            with open(os.path.join(OUT, name + ".log"), "w") as run_log:
                p = subprocess.Popen(cmd, cwd=run_dir, env=dict(env, **more), stdout=run_log, stderr=subprocess.STDOUT,
                                     start_new_session=True)
                time.sleep(8)
                looks(os.path.join(OUT, name + ".log"))
                os.killpg(p.pid, signal.SIGTERM)
                p.wait()

        def picture(name):
            time.sleep(1)
            subprocess.run(IM + ["import", "-window", "root", os.path.join(OUT, name + ".png")], env=env)

        def reach(log_file, line):
            """Down to the line that starts so, in the list shown."""
            for _ in range(12):
                now = [l for l in open(log_file, errors="replace") if "focus: " in l]
                if now and now[-1].split("focus: ")[1].startswith(line):
                    return
                key("Down")
                time.sleep(0.3)
            fail(f"no line {line!r} in {log_file}")

        def no_room(log_file):
            key("y")             # the bell
            reach(log_file, "A game was sent")   # the two others are on the console by now
            picture("06_bell")
            key("Return")
            picture("07_no_room")
            key("Return")        # what to do about it
            picture("08_make_room")
            key("Down")
            key("Return")        # refused, the server told why
            wait_told("no room", lambda t: "failed space" in t["states"].values())

        def capped(log_file):
            key("y")
            reach(log_file, "A game was sent")
            key("Return")
            time.sleep(1)
            reach(log_file, "Demo shelf")
            key("Return")
            picture("09_age_limit")
            if told()["accept"] != "ask":
                fail("an account with an age limit does more than ask: " + repr(told()))

        def before(log_file):
            key("y")
            reach(log_file, "Sign in to Demo shelf again")
            picture("10_sign_in_again")

        start("no_room", no_room, PULKA_SIM_FREE_MB="1024")
        start("age_limit", capped, PULKA_SIM_SENT="child")
        start("before", before, PULKA_SIM_SENT="old")
        if told()["accept"]:
            fail("an access without the right told the server something")

    finish(next_starts)

# The "wishes" scenario: one wishlist for this console and the account on its server. Nothing before the answer, one list from
# Home, a game removed here, one added there, then the list deleted from the server. The next start: an access from before.
if WISHES:
    data_dir = os.path.join(run_dir, "pulka_data")
    there = os.path.join(data_dir, "sim_lantern", "wishes.json")
    MEADOWS, SALT = "0100DE00001B0000", "0100DE0100010000"
    ADDED = {"0100DE0100020000": "Lanterns of Autumn", "0100DE0100030000": "Harbour of Echoes", "0100DE0100040000": "The Paper Comet"}

    def account():
        """The title ids of the account's list."""
        return {i["key"].split("/")[1] for i in read_json(there)["items"] if not i.get("deleted")}

    def here():
        """Those of this console's."""
        path = os.path.join(data_dir, "wishlist.txt")
        end = time.time() + 5
        while True:   # a save removes the file before renaming the new one over it (paths::atomic_write)
            try:
                with open(path, encoding="utf-8") as f:
                    return {l.strip() for l in f if len(l.strip()) == 16}
            except FileNotFoundError:
                if time.time() > end:
                    raise
                time.sleep(0.05)

    def wait_lists(what, test, most=30):
        end = time.time() + most
        while not (os.path.exists(there) and test()):
            if time.time() > end:
                fail(f"{what}: there {os.path.exists(there) and account()}, here {here()}")
            time.sleep(0.25)

    time.sleep(3)                # the catalogue read
    before = here()
    for _ in range(6):           # down to the wishlist
        key("Down")
        if logged("shore: list 'wished'", 1.5):
            break
    shot("01_home_list")
    if os.path.exists(there):
        fail("the account's list was read before the player agreed")
    key("Right", 8)              # the last tile: the whole list
    key("Return")
    time.sleep(1.5)
    shot("02_list")
    key("Up")
    go_to("Your account on Demo shelf", "Up")
    key("Return")
    time.sleep(0.5)
    shot("03_question")
    if os.path.exists(there):
        fail("the account's list was read before the player agreed")
    key("Return")                # one list
    wait_lists("one list", lambda: account() == here() and here() >= before | {MEADOWS, SALT})
    time.sleep(1.5)
    shot("04_one_list")
    key("Down")                  # the first game, removed
    first = here()
    key("x")
    wait_lists("removed there too", lambda: len(here()) == len(first) - 1 and account() == here())
    shot("05_removed")
    # Another device of the account wishes for more, a second row of them: the screen looks as it opens.
    key("Escape")
    listed = read_json(there)
    for added, name in ADDED.items():
        listed["rev"] += 1
        listed["items"].append({"key": "switch/" + added, "value": {"platform": "switch", "title_id": added, "name": name},
                                "updated": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), "rev": listed["rev"]})
    json.dump(listed, open(there, "w", encoding="utf-8"))
    key("Right", 8)
    key("Return")
    wait_lists("added here too", lambda: here() >= set(ADDED))
    time.sleep(1)
    shot("06_from_the_account")
    key("Up")                    # to the account's line
    key("Return")
    time.sleep(0.5)
    shot("07_shared")
    kept = here()
    key("Down")                  # stop, and delete it from the server
    key("Return")
    time.sleep(1)
    shot("08_deleted")
    wait_lists("deleted there", lambda: not account())
    if here() != kept:
        fail("this console's list changed when the server's was deleted")

    def next_starts():
        """Signed in from before Pulka could share it: the bell of the Boréale look offers to sign in again."""
        config = read_json(os.path.join(data_dir, "config.json"))
        config["look_extra"]["values"]["kit/appearance"] = "boreale"
        json.dump(config, open(os.path.join(data_dir, "config.json"), "w", encoding="utf-8"))
        for f in ("wish_sync.json", "sim_lantern/wishes.json"):
            if os.path.exists(os.path.join(data_dir, f)):
                os.remove(os.path.join(data_dir, f))
        with open(os.path.join(OUT, "before.log"), "w") as run_log:
            p = subprocess.Popen(cmd, cwd=run_dir, env=dict(env, PULKA_SIM_WISHES="old"), stdout=run_log, stderr=subprocess.STDOUT,
                                 start_new_session=True)
            time.sleep(8)
            key("y")
            for _ in range(12):
                now = [l for l in open(os.path.join(OUT, "before.log"), errors="replace") if "focus: " in l]
                if now and now[-1].split("focus: ")[1].startswith("Sign in to Demo shelf again"):
                    break
                key("Down")
                time.sleep(0.3)
            else:
                fail("the bell does not offer to sign in again")
            time.sleep(1)
            subprocess.run(IM + ["import", "-window", "root", os.path.join(OUT, "09_before.png")], env=env)
            os.killpg(p.pid, signal.SIGTERM)
            p.wait()
        if os.path.exists(there):
            fail("an access without the right read the account's list")

    finish(next_starts)

# The "releases" scenario: what a wished game's release looks like, from Home to the bell.
if RELEASES:
    time.sleep(3)                # the catalogue read
    for _ in range(6):           # down to the wishlist
        key("Down")
        if logged("shore: list 'wished'", 1.5):
            break
    time.sleep(1)
    shot("01_home_list")
    key("Right", 8)              # the last tile: the whole list
    key("Return")
    time.sleep(1.5)
    shot("02_list")
    key("Right")
    key("Return")                # the second: to come on a day
    time.sleep(1)
    shot("03_sheet")
    key("Return")                # its eShop page
    time.sleep(1)
    shot("04_eshop")
    key("Escape")
    time.sleep(0.5)
    key("Escape")                # back on Home
    time.sleep(1)
    key("y")                     # the bell
    time.sleep(1)
    shot("05_bell")
    finish()

# The "server_services" scenario: a server that proposes its services (SPEC.md § 5.12). Its page lists them; the saves
# are turned on after a yes that names the server, managed, then turned off; Messages opens the conversation.
if SERVER_SERVICES:
    answers = os.path.join(run_dir, "pulka_data", "services.json")

    def yes_to_saves():
        if not os.path.exists(answers):
            return False
        with open(answers, encoding="utf-8") as f:
            return '"saves": true' in json.dumps(json.load(f))

    time.sleep(3)                # Home reads the server
    key("Down", 2)               # the Catalogue
    key("Right")
    key("Return")                # the server's sheet
    time.sleep(1)
    server_page()
    go_to("Game saves")
    shot("01_services")
    if yes_to_saves():
        fail("saves are on before anyone said yes")
    key("Return")
    time.sleep(1)
    shot("02_ask")
    key("Right")
    key("Return")
    time.sleep(1.5)
    shot("03_on")
    if not yes_to_saves():
        fail("the yes to send saves was not kept")
    key("Return")                # Manage or turn off
    time.sleep(1)
    shot("04_actions")
    key("Return")                # Manage
    time.sleep(1)
    shot("05_manage")
    key("Escape")
    time.sleep(1)
    key("Return")
    time.sleep(1)
    key("Down")                  # Turn off
    key("Return")
    time.sleep(1.5)
    shot("06_off")
    if yes_to_saves():
        fail("the saves are still on once turned off")
    go_to("Messages")
    key("Return")                # the conversation, not the settings
    time.sleep(2)
    shot("07_messages")
    key("Escape")
    time.sleep(1)
    go_to("Games")               # the switches, a family each
    key("Down", 12)              # to the last one
    shot("08_switches")
    go_to("Games", "Up")
    key("Return")
    time.sleep(1.5)
    shot("09_games_off")
    with open(answers, encoding="utf-8") as f:
        if '"off"' not in f.read():
            fail("the switch turned off was not kept")
    key("Escape")                # the server's sheet
    time.sleep(1)
    key("Escape")                # the Catalogue, which says why it is empty
    time.sleep(2)
    key("Right")                 # out of the sidebar
    time.sleep(1)
    shot("10_catalogue_off")
    finish()

# The "server_terms" scenario: a server whose owner requires part of what the console may share. Paired before that, the
# console is held: it says so and shows what is asked, and its messages stay there and lead to it. Refused, the server is
# called no more, and the account screen says so and leads to what is asked: agreed to there, the account is read and its
# games come back.
if SERVER_TERMS:
    if not logged("the server asks for more than was agreed to", 25):
        fail("what the server requires was not shown")
    time.sleep(1)
    shot("01_now_asks")
    key("Escape")                # left for later
    time.sleep(1)
    key("Down", 2)               # the Catalogue
    time.sleep(1)
    shot("02_held")
    key("Right")                 # its pills
    key("Return")                # the server's menu: its messages stay there
    go_to("Messages")
    shot("03_menu")
    key("Return")
    time.sleep(2)
    shot("04_messages_asks")
    key("Escape")                # left for later
    time.sleep(1)
    shot("05_messages")
    key("Escape")                # back on the pills
    time.sleep(1)
    key("Down")                  # "See what it asks for"
    key("Return")
    time.sleep(1.5)
    key("Right")
    key("Down")                  # Refuse
    key("Return")
    if not logged("the server's terms refused", 10):
        fail("the refusal was not taken")
    time.sleep(1.5)
    shot("06_refused")
    key("Return")                # the notice
    if not logged("the server is not called, what it requires was refused", 10):
        fail("the server refused was called again")
    time.sleep(1)
    shot("07_away")
    # The screens shared by every app say it too, and lead to what it asks: left again, they stay readable.
    key("Left", 2)               # the tabs
    key("Down", 2)               # Connections
    key("Right")
    go_to("My account")
    key("Return")
    time.sleep(2)
    shot("08_account_asks")
    key("Escape")                # left for later
    time.sleep(1)
    shot("09_account")
    key("Return")                # its way back to what is asked
    time.sleep(1.5)
    key("Right")                 # Agree
    key("Return")
    if not logged("the server's terms agreed to: [system,view]", 10):
        fail("the agreement was not taken")
    time.sleep(3)
    shot("10_account_agreed")    # read again by itself
    key("Escape")
    time.sleep(1)
    key("Left")                  # the tabs
    key("Up", 2)                 # the Catalogue
    if not logged("server read: ", 20):
        fail("the server's games did not come back")
    time.sleep(2)
    shot("11_agreed")
    finish()

# The "terms_download" scenario: a download queued before its server asked for more. It waits, said without a screen of
# its own; its menu leads to what the server requires, and once agreed to it goes on from the queue.
if TERMS_DOWNLOAD:
    queue_file = os.path.join(run_dir, "pulka_data", "queue.json")
    if not logged("the server asks for more than was agreed to", 25):
        fail("what the server requires was not shown")
    time.sleep(1)
    key("Escape")                # left for later
    if not logged("held, its server waits for an agreement", 10):
        fail("the download of a server that holds Pulka does not wait")
    time.sleep(1)
    key("Left", 2)               # the tabs
    key("Down", 3)               # Downloads
    time.sleep(1.5)
    key("Right")                 # into it: the download that waits
    time.sleep(1)
    shot("01_waits")
    key("Return")                # its menu
    time.sleep(1.5)
    shot("02_menu")
    if focused() != "See what it asks for":
        fail(f"the menu of a download that waits for an agreement opens on {focused()!r}")
    key("Return")
    time.sleep(1.5)
    shot("03_asks")
    key("Right")                 # Agree
    key("Return")
    if not logged("the server's terms agreed to: [system,", 10):
        fail("the agreement was not taken")
    for _ in range(60):
        job = read_json(queue_file)["jobs"][0]
        if job.get("state") == "done":
            break
        time.sleep(0.5)
    else:
        fail(f"the download did not go on: {job.get('state')!r} {job.get('error')!r}")
    time.sleep(1.5)
    shot("04_done")
    finish()

# The "server_sharing" scenario: what a server asks of the console, in one question. Nothing sent before the answer; all of
# it accepted, what then leaves; how fast a download went, kept and shown; two things stopped from Connections; the server
# deleted, its access and what was shared withdrawn there too. The next starts: agreed to again, a download's figures in the
# document of the next day, then the server deleted while it does not answer.
if SERVER_SHARING:
    data_dir = os.path.join(run_dir, "pulka_data")
    shelf_dir = os.path.join(data_dir, "sim_lantern")

    def there():
        """What the server has: {} when it was told nothing."""
        try:
            with open(os.path.join(shelf_dir, "telemetry.json"), encoding="utf-8") as f:
                return json.load(f)
        except FileNotFoundError:   # nothing yet, or being replaced: atomic_write() leaves no file for a moment
            return {}

    def wait_there(what, test, most=20):
        end = time.time() + most
        while not test(there()):
            if time.time() > end:
                fail(f"{what}: the server has {there()!r}")
            time.sleep(0.25)
        return there()

    def servers():
        return read_json(os.path.join(data_dir, "sd", "config", "boreale", "servers.json"))["servers"]

    def kept_speeds():
        """The downloads kept to be told to the one server there is."""
        return [d for s in read_json(os.path.join(data_dir, "sharing.json"))["servers"].values() for d in s.get("transfers", [])]

    def slow_download(game):
        """From the rail on Home: the catalogue's `game`-th one installed with its updates, their figures kept, and nothing
        else of them. Ends on the rail, on the Catalogue."""
        key("Down", 2)           # the Catalogue
        key("Right", 2)          # into it: the pills
        key("Down")              # the first game
        if game:
            key("Right", game)
        key("Return")
        time.sleep(1)
        key("Return")            # everything it has
        end = time.time() + 20
        while not kept_speeds():
            if time.time() > end:
                fail("how fast the download went was not kept")
            time.sleep(0.25)
        time.sleep(1)            # the last package of it
        if any(set(d) - {"week", "bytes", "ms", "spent", "link", "bars", "storage"} for d in kept_speeds()):
            fail("a download kept says more than how fast it went: " + repr(kept_speeds()))
        key("Escape")

    def accept(question):
        """The question that comes by itself, and "Turn it all on"."""
        if not logged("sharing asked: [", 15):
            fail("the server's question did not come")
        time.sleep(1)
        shot(question)
        if there():
            fail(f"something was shared before anybody agreed: {there()!r}")
        key("Up")                # the focus is on Choose
        key("Return")
        return wait_there("after the yes", lambda t: "document" in t.get("telemetry", {}))["telemetry"]["document"]

    def delete_server(sheet, asked):
        go_to("Manage this server", "Down", 12)
        shot(sheet)
        key("Return")
        time.sleep(1.5)
        key("Right")             # from the app's lines to the server's settings
        go_to("Remove this server", "Down", 12)
        key("Return")
        time.sleep(1)
        shot(asked)
        key("Right")
        key("Return")
        end = time.time() + 15
        while servers():
            if time.time() > end:
                fail("the server deleted is still in servers.json")
            time.sleep(0.25)
        time.sleep(1)

    document = accept("01_question")
    shot("02_accepted")
    # The time played is another homebrew's to say, whatever the server asks for.
    if sorted(document) != sorted(["schema", "consent", "uses", "history_days", "rankings_accounts", "app", "system", "apps", "homebrew", "transfers"]):
        fail("not the sections Pulka says it sends: " + repr(sorted(document)))
    if document["app"].get("name") != "Pulka" or set(document["system"]) - {"model", "version", "custom", "modules"}:
        fail("the system says more than its version, its model, Atmosphère and the agent: " + repr(document["system"]))
    if not document["apps"] or any(set(a) - {"title_id", "app_id", "type", "version_code", "version_name"} for a in document["apps"]):
        fail("the games are not there, or say more than which and their version: " + repr(document["apps"]))
    by = {h["source"]: h for h in document["homebrew"]}
    # What came from a source is told as one put there by hand: neither the source nor its key.
    manual = [h for h in document["homebrew"] if h["source"] == "manual"]
    if (by.get("server", {}).get("id") != "org.example.lamplight" or {"name": "Field Notes", "source": "manual", "version": "0.4"} not in manual
            or not any(h["name"] == "Card Keeper" for h in manual) or any(set(h) != {"name", "source", "version"} for h in manual)):
        fail("not the homebrew of the card: " + repr(document["homebrew"]))
    if "my copy" in json.dumps(document):
        fail("the name of a file left the console")
    if document["transfers"].get("groups"):
        fail("a download from before the yes was told: " + repr(document["transfers"]))
    slow_download(0)
    key("Down", 2)               # Connections
    key("Right")
    go_to("Sharing with the server")
    shot("03_preferences")
    key("Return")
    time.sleep(1.5)
    shot("04_setting")
    key("Right")                 # Save
    key("Down", 2)               # past "Check all": the speeds sent
    key("Return")
    time.sleep(1)
    shot("04b_speeds")
    key("Escape")
    key("Left")
    go_to("The download speed", "Down", 30)
    key("Return")
    go_to("The homebrew", "Up", 30)
    key("Return")
    key("Right")
    key("Up", 2)                 # Save
    shot("05_before_save")
    key("Return")
    time.sleep(1)
    shot("06_stop_asked")
    key("Right")
    key("Return")
    wait_there("two things stopped", lambda t: not {"homebrew", "transfers"} & set(t["telemetry"]["document"]))
    if kept_speeds():
        fail("the speeds are still on the card once stopped: " + repr(kept_speeds()))
    time.sleep(1)
    shot("07_stopped")
    key("Escape")
    time.sleep(1)
    key("Escape")                # the rail
    key("Up", 2)                 # the Catalogue
    key("Right")
    key("Return")                # the server's menu
    time.sleep(1)
    known = open(os.path.join(data_dir, "sd", "config", "boreale", "servers.json"), encoding="utf-8").read()
    delete_server("08_server_menu", "09_delete_asked")
    shot("10_deleted")
    if there() != {"withdrawn": 1}:
        fail("the server still has something of this console: " + repr(there()))

    def start_again(which):
        global log, proc
        log = open(os.path.join(OUT, "app.log"), "w")
        proc = subprocess.Popen(cmd, cwd=run_dir, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        if not logged("start-up: first screen ready", 30):
            fail(f"no {which} start")

    def next_starts():
        """Agreed to again, a download told the next day, then the server deleted while it does not answer: gone from here,
        and said."""
        open(os.path.join(data_dir, "sd", "config", "boreale", "servers.json"), "w", encoding="utf-8").write(known)
        os.remove(os.path.join(shelf_dir, "telemetry.json"))
        start_again("second")
        accept("11_question_again")
        time.sleep(1)
        slow_download(1)
        quit_app()
        kept = len(kept_speeds())
        path = os.path.join(data_dir, "sharing.json")
        book = read_json(path)
        for one in book["servers"].values():
            one["sent"] = 0      # a day later: one document a day at most
        with open(path, "w", encoding="utf-8") as f:
            json.dump(book, f)
        start_again("third")
        time.sleep(2)            # the console's games read
        key("Down", 4)           # Connections
        key("Right")
        go_to("Sharing with the server")
        key("Return")
        time.sleep(1)
        key("Escape")            # the main screen back on top: what is due leaves
        time.sleep(1)
        key("Escape")            # the rail
        key("Up", 4)             # Home
        told = wait_there("the next day", lambda t: t["telemetry"]["document"]["transfers"].get("groups"))["telemetry"]["document"]["transfers"]
        # 900 MB in 185 s and more, most of it waiting for bytes.
        group = told["groups"][0]
        if len(told["groups"]) != 1 or group["downloads"] != kept or not 4_000_000 < group["rate"] < 5_000_000 or group["slowed_by"] != {"network": kept}:
            fail("not the downloads that were measured: " + repr(told))
        time.sleep(1)
        key("Down", 2)           # the Catalogue
        key("Right")
        key("Return")
        time.sleep(1)
        open(os.path.join(shelf_dir, "down"), "w").close()
        delete_server("12_server_menu_down", "13_delete_asked_down")
        shot("14_deleted_down")
        if "document" not in there().get("telemetry", {}):
            fail("the server that did not answer was told: " + repr(there()))
        if focused() != "OK":
            fail(f"nothing says that the server still lists the console (the focus on {focused()!r})")
        stop_app(signal.SIGTERM)

    finish(next_starts)

if PEERS:
    book_path = os.path.join(run_dir, "pulka_data", "peers.json")

    def pins():
        return json.load(open(book_path)).get("pins", {}) if os.path.exists(book_path) else {}

    time.sleep(4)
    key("Down", 2)               # the Catalogue
    key("Right", 2)              # the pill that switches games and homebrew
    key("Return")
    key("Down")                  # Homebrew
    key("Return")
    time.sleep(2)
    homebrew_of("Demo shelf")    # Bivouac's own come beside a server's
    key("Down")                  # "Update all": Lamplight, which the other console has too
    key("Return")
    time.sleep(2)
    shot("01_question")
    if focused() != "Refuse":
        fail(f"the question does not start on Refuse (the focus on {focused()!r})")
    key("Return")                # refused: the file comes from the server
    time.sleep(2)
    if pins():
        fail("a refused console was pinned")
    if focused() != "OK":
        fail(f"the update did not end after a refusal (the focus on {focused()!r})")
    key("Return")                # "1 updated."
    time.sleep(1)
    key("Down")                  # Lamplight
    key("Return")
    time.sleep(1)
    shot("02_sheet")
    key("Return")                # Install again: a new install, so a new question
    time.sleep(2)
    if focused() != "Refuse":
        fail(f"the second install did not ask again (the focus on {focused()!r})")
    go_to("Always trust (pin)", "Up", 3)
    shot("03_pin")
    key("Return")
    time.sleep(2)
    if len(pins()) != 1:
        fail(f"{len(pins())} console(s) pinned in peers.json, 1 expected")
    key("Return")                # the end of the install
    time.sleep(1)
    key("Escape")                # the rail
    key("Down", 2)               # Connections
    key("Right")
    open_screen("Exchange with other consoles")
    go_to("Trusted consoles")
    shot("04_pref_rows")
    key("Return")
    time.sleep(1)
    shot("05_trusted_consoles")
    key("Return")                # the console: its fingerprint, the date, Cancel, Forget
    time.sleep(1)
    shot("06_console")
    key("Down")                  # Cancel comes first: a sheet never opens on a line that deletes
    key("Return")
    time.sleep(1)
    shot("07_forget")
    go_to("Forget this console", "Right", 3)
    key("Return")
    time.sleep(1)
    if pins():
        fail("the console forgotten in Connections is still in peers.json")
    shot("08_forgotten")
    go_to("Share homebrew with the network", "Up")
    key("Return")
    time.sleep(2)
    shot("09_sharing")
    key("Escape")
    key("Left", 3)               # the rail
    key("Up", 2)                 # the Catalogue
    key("Right", 2)
    key("Return")
    key("Up")                    # Games again
    key("Return")
    time.sleep(3)
    key("Down", 2)
    key("Right", 2)              # Nightbloom Tactics: its package states system 22.0.0
    key("Return")
    time.sleep(3)
    key("Return")                # Install everything: refused with its add-on, nothing queued
    time.sleep(1)
    shot("10_system_refused")
    if focused() != "OK":
        fail(f"the game made for a newer system was not refused (the focus on {focused()!r})")
    key("Return")
    time.sleep(1)
    key("Down")                  # the next row, from its start
    key("Right", 4)              # Sky Kingdom: Winds of Dawn: the server worked out it needs 21.0.0
    key("Return")
    time.sleep(3)
    key("Return")                # Install everything: a question, Cancel first
    time.sleep(1)
    shot("11_system_warned")
    if focused() != "Cancel":
        fail(f"no question before a game that may need a newer system (the focus on {focused()!r})")
    go_to("Download anyway", "Right", 3)
    key("Return")
    time.sleep(2)
    shot("12_system_accepted")
    finish()

if PARENTAL:
    time.sleep(4)
    key("Down", 2)               # the Catalogue
    key("Right", 2)              # the pill that switches games and homebrew
    key("Return")
    key("Down")                  # Homebrew
    key("Return")
    time.sleep(2)
    homebrew_of("Demo shelf")    # Bivouac's own come beside a server's
    key("Down", 2)               # Lamplight, which the other console has too
    key("Return")
    time.sleep(1)
    key("Return")                # Update: from the server, with no question
    time.sleep(2)
    shot("01_installed")
    if focused() != "OK":
        fail(f"the update did not end by itself (the focus on {focused()!r})")
    sessions = glob.glob(os.path.join(run_dir, "pulka_data", "logs", "sessions", "session_*.txt"))
    journal = open(max(sessions), errors="replace").read() if sessions else ""
    if "other consoles not asked: parental controls " + env["PULKA_SIM_COMM"] not in journal:
        fail("the parental controls did not stop the search for other consoles")
    if "trust: asking about a peer" in journal:
        fail("a console was offered in spite of the parental controls")
    key("Return")
    time.sleep(1)
    key("Escape")                # the rail
    key("Down", 2)               # Connections
    key("Right")
    open_screen("Exchange with other consoles")
    go_to("Share homebrew with the network")
    key("Return")
    time.sleep(1)
    shot("02_sharing_refused")
    if focused() != "OK":
        fail(f"sharing was turned on without a word (the focus on {focused()!r})")
    key("Return")
    time.sleep(1)
    key("Down")                  # the line that says why, there only now
    shot("03_sharing_paused")
    if focused() != "Exchange with other consoles":
        fail(f"nothing says that the exchange is paused (the focus on {focused()!r})")
    finish()

if NUP:
    time.sleep(5)                # the demo's pictures come
    key("Down", 2)               # the Catalogue
    key("Right", 2)              # into it: the pills
    key("Down")                  # the first game
    key("Right", 2)              # Frostline Tales: the demo's one game served as a NUP
    key("Return")
    time.sleep(3)
    shot("01_game_page")
    key("Return")                # "Base game": placed in Games
    time.sleep(1)
    key("Escape")                # back to the Catalogue
    key("Escape")                # the rail
    key("Down")                  # Downloads
    time.sleep(3)
    shot("02_downloads_running")
    games = os.path.join(run_dir, "pulka_data", "sd", "games")   # a Switch 2: one folder for the card's /Games/
    for _ in range(60):
        done = [f for f in os.listdir(games)] if os.path.isdir(games) else []
        if any(f.endswith(".nup") for f in done):
            break
        time.sleep(1)
    time.sleep(2)
    shot("03_downloads_done")
    placed = sorted(os.listdir(games)) if os.path.isdir(games) else []
    print("Games:", placed)
    if not any(f.startswith("Frostline Tales [") and f.endswith("][v0].nup") for f in placed):
        fail("the NUP was not placed in Games: " + repr(placed))
    if any(f.endswith(".part") for f in placed):
        fail("a .part file was left in Games: " + repr(placed))
    book = os.path.join(run_dir, "pulka_data", "placed.json")
    if not os.path.exists(book) or "Frostline Tales" not in open(book).read():
        fail("placed.json does not list the placed game")
    key("Up")                    # Catalogue
    key("Right", 2)
    key("Down")
    key("Right", 2)
    key("Return")
    time.sleep(3)
    shot("04_game_placed")
    # A Switch game on a Switch 2 goes to the same folder; no launcher is on the card: asked before anything is downloaded.
    key("Escape")                # the Catalogue
    time.sleep(1)
    key("Down")                  # another game, served as an NSP
    key("Return")
    time.sleep(3)
    shot("05_switch_game_page")
    key("Return")                # what the console does not have of it
    time.sleep(2)
    shot("06_no_launcher")
    if not logged("no launcher on the card reads NSP", 5):
        fail("nothing said that no launcher was found before the download")
    key("Right")
    key("Return")                # "Download anyway"
    for _ in range(60):
        done = os.listdir(games)
        if any(f.endswith(".nsp") for f in done) and not any(f.endswith(".part") for f in done):
            break
        time.sleep(1)
    time.sleep(4)
    shot("07_switch_game_placed")
    print("Games:", sorted(os.listdir(games)))
    if not any(f.endswith("][v0].nsp") for f in os.listdir(games)):
        fail("the Switch game was not placed in Games: " + repr(os.listdir(games)))
    # nx2-flow comes to the card, reading a folder of its own: asked before its setting is changed.
    card = os.path.join(run_dir, "pulka_data", "sd")
    for path, text in (("switch/nx2-flow/nx2-flow.nro", "x"), ("nx2-flow/menu.cfg", "fps=on\ngames=/nx2-flow/games\n")):
        os.makedirs(os.path.dirname(os.path.join(card, path)), exist_ok=True)
        with open(os.path.join(card, path), "w") as f:
            f.write(text)
    key("Right", 4)              # another game, not on the console: served as an NSZ, which nx2-flow does not read
    key("Return")
    time.sleep(3)
    key("Return")                # "Base game": converted or placed as it is?
    time.sleep(2)
    shot("07b_convert_question")
    if not logged("asking whether to convert", 5):
        fail("the conversion was not offered before the download")
    key("Return")                # "Convert to NSP", the first line
    for _ in range(60):
        if any(f.startswith("Paper Kingdoms [") and f.endswith(".nsp") for f in os.listdir(games)):
            break
        time.sleep(1)
    time.sleep(3)
    left = os.listdir(games)
    if any(f.startswith("Paper Kingdoms [") and (f.endswith(".nsz") or f.endswith(".part")) for f in left):
        fail("the downloaded NSZ or a .part was left after the conversion: " + repr(left))
    if not logged("bytes placed in 1 file(s)", 5):
        fail("the NSP was not made from the NSZ")
    key("Return")                # its page: placed, a launcher on the card
    time.sleep(3)
    shot("07b_launcher_game_placed")
    go_to("Remove from Games")
    key("Return")
    time.sleep(1)
    shot("08_remove_asked")
    key("Return")                # "Cancel": back in the Catalogue
    time.sleep(1)
    key("Return")                # the page again
    time.sleep(3)
    go_to("Open in…")
    key("Return")
    time.sleep(1)
    shot("09_games_folder_asked")
    menu = os.path.join(card, "nx2-flow", "menu.cfg")
    if open(menu).read() != "fps=on\ngames=/nx2-flow/games\n":
        fail("nx2-flow's setting was changed before the user agreed")
    key("Right")
    key("Return")                # "Change and open": Pulka quits, the launcher starts
    if not logged("games=/games set in", 10):
        fail("nx2-flow's games folder was not set")
    if open(menu).read() != "fps=on\ngames=/games\n" or open(menu + ".pulka.bak").read() != "fps=on\ngames=/nx2-flow/games\n":
        fail("menu.cfg or its copy is not as expected: " + repr(open(menu).read()))
    finish()

if SHEET:
    time.sleep(6)                # the demo's sheets come after the catalogue (lantern_app/fetch.cpp)
    key("Down", 2)               # the Catalogue
    time.sleep(2)
    key("Right")                 # into the Catalogue: the server pill
    key("Down")                  # the first game: not installed, so its page says what it takes once installed
    key("Return")
    time.sleep(3)
    shot("01_game_sheet")
    key("r", 2)                  # R twice: Updates, then Details
    time.sleep(1)
    key("Down", 4)               # down to the age ratings
    time.sleep(1)
    shot("02_game_details")
    key("Down", 3)               # its server's scores and popularity
    time.sleep(1)
    shot("02b_game_reviews")
    key("Down", 14)              # the other stores, who the texts come from
    time.sleep(1)
    shot("02c_game_sources")
    key("Up", 30)                # back up to the tabs
    key("l", 2)                  # the Overview: its server's screenshots and the games like it
    time.sleep(1)
    key("Down", 4)
    time.sleep(1)
    shot("02d_game_screenshots")
    key("Down", 2)
    time.sleep(1)
    shot("02e_game_alike")
    key("Escape")                # back to the Catalogue
    key("Down")                  # the second row
    key("Right", 3)              # Orbit Kitchen: a game with an update
    key("Return")
    time.sleep(3)
    key("r")                     # R: Updates, with the version names
    time.sleep(1)
    shot("03_game_updates")
    finish()

if SERVER_CHARTS:
    def home_chart():
        return json.load(open(os.path.join(run_dir, "pulka_data", "config.json"), encoding="utf-8")).get("home_chart")

    time.sleep(6)                # the catalogue, then the demo's Atlas files
    key("Right")
    key("Down", 9)               # Home's row of charts: nothing was looked at yet, so the server's most played
    time.sleep(1)
    shot("01_home_chart")
    key("v")
    time.sleep(2)
    shot("02_most_played")
    key("Down")
    time.sleep(1)
    shot("03_rising")
    key("Down", 2)               # the most installed, then the most downloaded
    time.sleep(1)
    shot("04_most_downloaded")
    if not (home_chart() or "").endswith("/most-downloaded"):
        fail(f"the server's four charts are not the first, or the last one looked at is not kept for Home: {home_chart()!r}")
    key("Down")                  # Atlas' first
    time.sleep(1)
    shot("05_atlas")
    if home_chart() != "atlas/score":
        fail(f"Atlas' charts do not follow the server's: {home_chart()!r}")
    key("Up", 4)
    time.sleep(1)
    key("Right")
    key("Return")                # its first game
    time.sleep(3)
    key("l")                     # L: Details, the last tab
    time.sleep(1)
    go_to("Title ID")   # just above the figures and places
    time.sleep(1)
    shot("06_game_places")
    key("Escape")
    key("Escape")                # Home
    time.sleep(1)
    key("Escape")                # the rail
    key("Down", 2)               # the Catalogue
    key("Right")
    key("Right", 5)              # its last chip but Charts: the section
    key("Return")
    time.sleep(1)
    shot("07_sections")
    key("Down")                  # the first of them, a shelf of the server's own
    key("Return")
    time.sleep(2)
    shot("08_section_order")
    if not logged("section 1 chosen"):
        fail("no section of the server was chosen")

    def next_starts():
        """The same lists in the light theme, then a server that has none yet."""
        global log, proc
        file = os.path.join(run_dir, "pulka_data", "config.json")
        for name, ranks in (("09_light", True), ("10_no_list_yet", False)):
            config = json.load(open(file, encoding="utf-8"))
            config.update({ "theme": "light", "home_chart": "" })
            json.dump(config, open(file, "w", encoding="utf-8"))
            if not ranks:
                del env["PULKA_SIM_RANKINGS"]
                env["PULKA_SIM_SHARING"] = "on"
            log = open(os.path.join(OUT, "app.log"), "w")
            proc = subprocess.Popen(cmd, cwd=run_dir, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
            if not logged("start-up: first screen ready", 30):
                fail("no other start")
            time.sleep(6)
            if not ranks:
                key("Escape")    # its question on sharing: later
                time.sleep(1)
            key("Right")
            key("Down", 9)       # Home's charts
            key("v")
            time.sleep(2)
            if not ranks:
                key("Up", 6)     # Atlas' list is the one open: the server's line is above
                time.sleep(1)
            shot(name)
            stop_app(signal.SIGTERM)
            proc.wait(5)

    finish(next_starts)

if ATLAS:
    time.sleep(6)                # the demo's Atlas files come (action/popular_flow.cpp), and the rows they change
    key("Down", 2)               # the Catalogue
    key("Right", 4)              # the Order pill
    key("Return")
    go_to("Best known", "Down")
    key("Return")
    time.sleep(2)
    key("Down")                  # the first game: the one the demo's Atlas gives the best score
    key("Return")
    time.sleep(3)
    shot("01_game_atlas")
    key("Down", 4)               # down the Overview, to its series row
    time.sleep(1)
    shot("02_game_series")
    key("Up", 4)
    key("r", 3)                  # R three times: Updates, Add-ons, Details
    time.sleep(1)
    key("Down", 4)
    time.sleep(1)
    shot("03_game_details")
    key("Down", 5)               # into its rows
    time.sleep(1)
    shot("04_game_details_more")
    key("Down", 14)
    time.sleep(1)
    shot("05_game_details_end")
    # The game players rate best (IGDB), with the reviews of Steam: its tiles of reviews, its size bar.
    key("Escape")                # back to the Catalogue
    key("Up")                    # the pills above the games: the Order pill, where the focus was left
    key("Return")
    go_to("Best rated by players", "Down")
    key("Return")
    time.sleep(2)
    key("Down")                  # the first game
    key("Return")
    time.sleep(3)
    shot("06_game_reviews")
    key("r", 2)                  # R twice: Add-ons, then Details
    time.sleep(1)
    key("Down", 5)
    time.sleep(1)
    shot("07_game_reviews_details")
    key("Down", 5)
    time.sleep(1)
    shot("08_game_reviews_more")
    # The charts: Home's one row of them (its covers' Y), the screen's column, its games, one opened and back.
    key("Escape")                # back to the Catalogue
    key("Escape")                # to the rail
    key("Up", 2)                 # Home
    time.sleep(1)
    key("Right")
    key("Down", 9)               # down to the charts' row
    time.sleep(1)
    shot("09_home_chart")
    key("v")
    time.sleep(2)
    key("Down", 3)               # past Trending and the critics', to the players'
    time.sleep(1)
    shot("10_charts")
    key("Right")                 # into its games
    key("Down")
    shot("11_charts_game")
    key("Return")
    time.sleep(2)
    key("Escape")
    key("Escape")                # back to Home, whose row is now the chart looked at last
    time.sleep(2)
    shot("12_home_chart_chosen")
    saved = json.load(open(os.path.join(run_dir, "pulka_data", "config.json"))).get("home_chart")
    if saved != "atlas/players":
        fail(f"the chart looked at last is not kept for Home: {saved!r}")
    finish()

ready = [l for l in log_lines() if "start-up: first screen ready after" in l]
m = re.search(r"after (\d+) ms", ready[0]) if ready else None
if not m or int(m.group(1)) < intro:
    fail("the first screen came before the end of the intro: " + (ready[0].strip() if ready else "no line"))

# The demo's pictures come one after the other (action/library_icons.cpp),
# Home's first: a moment for them, so the Library's icons are there for its
# screenshot.
time.sleep(4)

# The tabs, down the rail: Home, Library, Catalogue, Downloads | Connections, Preferences, Help and about.
shot("00_home")
key("Down")
shot("01_library")
key("Right")                 # into the Library: the pill that switches games and homebrew
key("Return")
key("Down")                  # Homebrew
key("Return")
time.sleep(2)
shot("01_library_homebrew")
key("Escape")                # back to the rail
key("Down")
time.sleep(3)                  # its covers come as the tab opens: a slow runner drew the last ones after the shot
shot("12_catalogue")
key("Right")                 # into the Catalogue: the server pill
key("Right")                 # the pill that switches games and homebrew
key("Return")
key("Down")                  # Homebrew
key("Return")
time.sleep(2)
shot("12_catalogue_homebrew")
key("Escape")                # back to the rail
key("Down")
shot("11_downloads")
key("Down")
shot("02_connections")
key("Down")
shot("02_preferences")
key("Right")                 # into Preferences, a menu of short screens
go_to("Language")
key("Return")
shot("03_language_picker")
key("Escape")
open_screen("Appearance", "Up")
shot("04_appearance")
go_to("Theme")
key("Return")
shot("04_theme_picker")
key("Up")                    # Light (the focus starts on the theme chosen, Dark)
key("Return")
shot("05_light_theme")
key("Return")                # the picker again, on Light: back to Dark
key("Down")
key("Return")
go_to("Palette", "Up")       # Landscape, which Pulka comes with: its night behind the screens
key("Return")
go_to("Landscape", "Down")
shot("05_palettes")
key("Return")
time.sleep(1)
shot("05_landscape")
if json.load(open(os.path.join(run_dir, "pulka_data", "config.json"))).get("theme_file") != "@res/themes/landscape/theme.theme":
    fail("the palette was not set to Landscape")
key("Return")
go_to("Default", "Up")
key("Return")
time.sleep(1)
key("Escape")                # back on the line that opened the screen
if focused() != "Appearance":
    fail(f"B left Appearance for {focused()!r}, not for its line")
# Preferences › Downloads, and what one of its settings is for.
open_screen("Downloads")
shot("05_download_settings")
setting_help()
time.sleep(0.6)
shot("05_setting_help")
if not logged("setting help opened: pulka/help/connections", 5):
    fail("ZL shows no help for the connections of a download")
key("Escape", 2)
key("Left")                  # back to the rail
key("Up")                    # Connections
key("Right")
open_screen("Exchange with other consoles")
shot("14_exchange")
key("Escape")
open_screen("Game information")
shot("14_game_information")
# Where a game's information comes from: the order, a source moved up, then back to automatic.
open_screen("Sources of information")
shot("14_info_sources")
go_to("2. Your servers", "Down")
key("Return")
time.sleep(1)
shot("14_info_source_sheet")
go_to("Move up", "Down")
key("Return")
time.sleep(1)
shot("14_info_sources_moved")
if not logged('order "server,console,nlib,atlas"', 5):
    fail("moving a source up does not keep the new order")
go_to("Order", "Up")
key("Return")
time.sleep(1)
go_to("Back to automatic", "Down")
key("Return")
time.sleep(1)
if not logged("back to the automatic order", 5):
    fail("the automatic order cannot be taken back")
key("Escape")
key("Escape")
# Connections › Components, then the agent's page.
go_to("Components")
key("Return")
time.sleep(1)
go_to("Check now", "Down")
key("Return")
time.sleep(6)                # what it found is said, then gone
go_to("Boréale agent", "Up")
shot("15_agent")
key("Return")
time.sleep(1)
shot("15_agent_release")
key("Escape")
# Under the components, the time server: the region, then the server (boreale-kit's picker); the agent's agent.conf follows.
go_to("Time server", "Down")
shot("16a_ntp_row")
key("Return")
time.sleep(1)
shot("16b_ntp_region")
key("Return")                # the region of the current server
time.sleep(1)
shot("16c_ntp_server")
key("Down")
key("Return")
time.sleep(2)
shot("16d_ntp_set")
agent_conf = os.path.join(run_dir, "pulka_data", "sd", "config", "boreale", "agent.conf")
if "ntp_server=" not in (open(agent_conf).read() if os.path.exists(agent_conf) else ""):
    fail("picking a time server does not write the agent's copy")
key("Escape")
# Connections › Home Assistant: whether Pulka's state goes there, and the broker (link.conf), a made-up one.
go_to("Home Assistant", "Up")
open_screen("Home Assistant")
shot("16_home_assistant")
go_to("Connection to the broker")
key("Return")
time.sleep(1)
shot("16_link_conf")
key("Escape", 2)
# Connections › The Boréale universe (boreale-kit's screen): the made-up Lantern,
# then Boréale's sites, the focused one's address as a QR code beside the list.
go_to("The Boréale universe")
shot("14_universe_line")
key("Return")
time.sleep(0.6)              # its entrance over
if not logged("universe opened: 1 other homebrew(s), 5 group(s) of sites", 5) or logged("no sites to list"):
    fail("the Boréale universe does not list the other homebrew and the sites")
shot("14_universe")
key("Down")                  # Boréale's own site
shot("14_universe_site")
key("Return")                # its code, larger
time.sleep(0.6)
shot("14_universe_code")
key("Return")                # OK
time.sleep(0.6)
key("Escape")
key("Left")                  # back to the rail, on Connections
key("Down", 2)               # Help and about
shot("06_about")
# −: Preferences, from anywhere on the main screen.
key("minus")
shot("07_minus_preferences")
key("Escape")
key("Down")                   # the rail, from Preferences: Help and about again
# Seven presses of Y on About's header (boreale-kit's card, the first thing
# the focus reaches) turn the developer mode on.
key("Right")
key("y", 7)
if not logged("developer mode: on"):
    fail("seven presses of Y on the header did not turn the developer mode on")
shot("08_dev_enabled")
open_screen("Updates")
shot("06_updates")
key("Escape")
go_to("Help & diagnostics")
key("Return")
# The seven presses' toasts gone (each on its own timer: one still fading
# out or not depended on a few milliseconds), the screen alone.
pause(6)
shot("09_help")
key("Escape")
open_screen("Logs and reports")
shot("09_logs")
key("Escape")
go_to("Developer", "Down", 10)
key("Return")
time.sleep(1)
shot("09_developer")
go_to("Show the diagnostic report", "Down", 40)
key("Return")
time.sleep(1)
shot("10_dev_report")
if not logged("main screen opened"):
    fail("the main screen was never opened")
# The bell's list (Y on About), the other homebrew's section, the recent messages at its end.
key("Escape")
key("Escape")
key("Left")
key("y")
time.sleep(1)
if not logged("1 other homebrews", wait=5):
    fail("the bell's list does not read the other homebrew's notices")
shot("13_notices")
go_to("Downloading Star Kart Racers", "Down", 20)
time.sleep(1)
shot("13_notices_others")
key("Down", 20)   # the messages gone by, last
time.sleep(1)
shot("13_notices_recent")
key("Escape")
# The Catalogue's first game's page (the Catalogue's tiles say nothing of their
# focus to the log, so by position: the rail's Catalogue, into its pills, back to
# the games, down to the first tile). Last, after every screen the references compare.
key("Left")                  # the rail, on Help and about
key("Up", 4)                 # Preferences, Connections, Downloads, Catalogue
key("Right")                 # the server pill
key("Right")                 # the pill that switches games and homebrew: it was left on Homebrew
key("Return")
go_to("Games", "Up")
key("Return")
time.sleep(2)
key("Down")                  # the first game
key("Return")
time.sleep(2)
shot("15_game_sheet")
key("r", 2)                  # R twice: Updates, then Details
time.sleep(1)
shot("16_game_details")
key("Down", 14)              # into its rows, down the page
time.sleep(1)
shot("17_game_details_end")
# A on a fact browses the Catalogue by it: its page again, its publisher.
key("Escape")
time.sleep(1)
key("Return")
time.sleep(2)
key("r", 2)
time.sleep(1)
key("Down")
key("Return")
time.sleep(3)
shot("18_game_browse")
key("Escape")
# The Library's lists exported (the menu of its last pill): the homebrew installed in CSV (the Library was left on Homebrew), then
# the games in PDF and the demo's wishlist in JSON.
exports = os.path.join(run_dir, "pulka_data", "exports")


def exported(stem, ext, wait=10):
    """The path of exports/<stem>_<date>.<ext>, waited for `wait` seconds, or a failure."""
    end = time.time() + wait
    while time.time() < end:
        found = glob.glob(os.path.join(exports, f"{stem}_*.{ext}"))
        if found and os.path.getsize(found[-1]):
            return found[-1]
        time.sleep(0.25)
    fail(f"no {stem} export (.{ext}) in {exports}")


def to_library_pills():
    """From the rail."""
    key("Up", 10)            # Home, the rail's first
    key("Down")              # Library
    key("Right")             # its first pill: games or homebrew


to_library_pills()
key("Right", 4)              # the last pill: the menu
key("Return")
go_to("Export")
key("Return")
go_to("CSV (spreadsheet)", "Up")
key("Return")
rows = open(exported("homebrew", "csv"), encoding="utf-8-sig").read().splitlines()
if len(rows) < 2 or "Available version" not in rows[0]:
    fail(f"the homebrew's export: {rows}")
key("Escape")
to_library_pills()
key("Return")
go_to("Games", "Up")
key("Return")
time.sleep(2)
key("Escape")
to_library_pills()
key("Right", 4)
key("Return")
go_to("Export")
shot("19_library_export")
key("Return")
go_to("Library", "Up")
shot("19a_library_export_what")
key("Return")
go_to("PDF")
shot("19b_library_export_format")
key("Return")
if not open(exported("library", "pdf"), "rb").read().startswith(b"%PDF-"):
    fail("the library's export is not a PDF")
shot("19c_library_exported")
key("Return")
go_to("Export")
key("Return")
go_to("Your wishlist")
key("Return")
go_to("JSON", "Up")
key("Return")
wished = json.load(open(exported("wishlist", "json"), encoding="utf-8"))
if wished.get("schema") != 1 or {r.get("on_server") for r in wished.get("rows", [])} != {"yes", "no"}:
    fail(f"the wishlist's export: {wished}")
# The requests for games, from the Catalogue's server menu: the demo server's,
# one of them declined with the reason. That server is on this network.
key("Escape")                # back to the rail
key("Up", 10)                # Home, the rail's first
key("Down", 2)               # the Catalogue
key("Right")                 # into it: the server pill, where the focus was left
key("Return")
go_to("Requests", "Down")
key("Return")
time.sleep(2)
shot("20_requests")
demo = json.load(open(os.path.join(run_dir, "pulka_data", "sd", "config", "boreale", "servers.json"), encoding="utf-8"))["servers"][0]
if not demo.get("lan_url") or demo.get("wan_url"):
    fail(f"the demo server is not one on this network: {demo}")
go_to("Moonlit Meadows", "Down")   # the declined one: its reason, whole
key("Return")
time.sleep(1)
shot("20_request_declined")
key("Return")                # OK: the requests again
key("Escape")
# What the other Boréale homebrews read of Pulka: its registry entry and
# its bell (boreale-link), written once the main screen opened.
sd = os.path.join(run_dir, "pulka_data", "sd", "config", "boreale")
app_conf = os.path.join(sd, "apps", "pulka.conf")
bell_file = os.path.join(sd, "notices", "pulka.json")
if not os.path.exists(app_conf) or "name=Pulka\n" not in open(app_conf).read():
    fail("Pulka is not in the Boréale homebrews' registry: " + app_conf)
try:
    bell = json.load(open(bell_file))
except (OSError, ValueError) as e:
    fail(f"Pulka's shared bell was not written: {e}")
if bell.get("schema") != 1 or bell.get("module") != "pulka" or not isinstance(bell.get("notices"), list):
    fail(f"Pulka's shared bell: {bell}")
# The installed games' names and icons, kept for the other Boréale homebrews
# (boreale-link's bl_cache) once the Library read them: the demo's games
# (a build without the demo has none).
if os.path.isdir(os.path.join(run_dir, "pulka_data", "sim_console", "control")):
    names_file = os.path.join(sd, "cache", "names.txt")
    names = open(names_file).read() if os.path.exists(names_file) else ""
    if not names.startswith("schema=1\n") or "=" not in names[len("schema=1\n"):]:
        fail("the installed games' names were not shared: " + names_file)
    if not os.listdir(os.path.join(sd, "cache", "icons")):
        fail("the installed games' icons were not shared")
finish()

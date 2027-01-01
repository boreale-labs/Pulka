#!/usr/bin/env python3
"""The website's screenshots (site/README.md): the app's screens its pages
show (tools/site_shots.py), taken from the web simulator in headless Chromium in
each language of the site, in the light and the dark theme, whole and as a phone
shows them: <out-dir>/<language>/<screen>-<theme>.webp and
<out-dir>/<language>/<screen>-phone-<theme>.webp, cut out of the 1280x720 canvas.
tools/build_site.py uses them when SITE_SCREENSHOTS names <out-dir>; without
them, the site has the English ones of images/screenshots/, which this
script also makes (--png: images/screenshots/<screen>.png, from the English
screens in the light theme).

The console is the smoke test's (the kit's web_smoke.py): the same moment (the
footer's clock too), the focus still, the demo library server, no Christmas
decor whatever the day. Four of its games are queued on the way, on a slow
network, so the Downloads show one installed, one coming in and two waiting, then
all on pause. The badge says the last release's version (.release-please-manifest.json), "dev"
before the first one: no picture shows a version nobody can install.

The screens are those of the Horizon look, which the simulator opens in. Which
one is up is read in the app's session journal (journalled()) and, for what
moves in it, in the picture: a press missed or one too many is a start taken
again, never a screen under its neighbour's name. The sign-in has a start of its
own (a console not signed in yet), and the real clock: the time left to approve
it is counted from the browser's, which a frozen one would falsify; the
picture leaves the footer and its clock out. Three more starts have servers of
their own: two that give the same big package at once, one that lets its
consoles give each other games, and one that stops answering, its games still
there from its mirrors.

--clips films two of them instead, a few silent seconds of the screen in use
(site_shots.CLIPS), into <out-dir>/<language>/<screen>-<theme>.mp4 and
-phone-<theme>.mp4. They are filmed in real time, which CI's machines cannot
follow: by hand, into site/assets/clips/, when one of the two screens changes.
Needs boreale-site's tools/clips.py (the submodule), Pillow and ffmpeg.

Usage: tools/site_screenshots.py <simulator-dir> <out-dir> [language…] [--png] [--clips] [--part=<n>/<parts>]
(the site's languages, site/i18n/*.json, by default; needs Playwright for
Python with Chromium; PLAYWRIGHT_CHROMIUM=<path> for a browser of its own, see chromium_path.py).
The languages are taken SITE_SCREENSHOT_JOBS at a time (the processors, by
default), each in a process and a browser of its own. --part takes one part of
them, for as many machines as there are parts (web.yml).
"""
import base64
import concurrent.futures
import functools
import glob
import http.server
import json
import multiprocessing
import os
import sys
import threading
import time

import chromium_path
import site_shots
from playwright.sync_api import sync_playwright

NOW = 1791471600   # the kit's web_smoke.py
FIXED = f"now={NOW}&still_focus=1&no_festive=1&look=horizon"
# The demo server's speed, in KB/s: its games are about 0.1 MB, so one stays in progress while its picture is taken.
SPEED = 5
CLIP_SPEED = 10   # filmed until the next one starts
START_S = 120
# The top and bottom of two sheets: the server's menu once it has said what it
# offers, its line about the messages too (a shorter one before), then the copies of Moss & Mortar's (source/sim/sim_server_saves.cpp).
SERVER_MENU = (72, 646)
SAVES_SHEET = (154, 646)
# The focus on the catalogue's servers' button, then on its first game: a point out of its ring, one on it.
SERVERS_RING = ((150, 84), (150, 98))
FIRST_RING = ((40, 250), (58, 250))
# The first download's way along the shore, the skier's: its line, from one end to the other.
WAY = (66, 1212, 463)
TRIES = 3
# The demo server's answers, read on a thread that shares the processor with
# SwiftShader: past a minute on a slow machine of the CI, four pages at once.
ANSWER_S = 180
# The game whose page is taken, the catalogue's second (tools/web_demo_games.json).
FENNEC = "0100DE0000090000"
# In the Catalogue's menu, from its first line to "Read again".
AWAY_READ = "down.a"
# Where the wrong screens are kept (web.yml gives them back when it fails).
WRONG = "shots-wrong"

# The page's date, from NOW on. Not Playwright's page.clock, which moves performance.now() too, and
# only in the page: the app's other threads are workers, which keep the real one. Its monotonic
# clock was then weeks apart from one thread to the other, and a line of the session journal
# logged on a worker held back every one after it: the main thread waited for the worker's time.
SET_CLOCK = """(now) => {
    const Real = Date;
    const shift = now - Real.now();
    globalThis.Date = class extends Real {
        constructor(...args) {
            if (args.length) super(...args);
            else super(Real.now() + shift);
        }
        static now() { return Real.now() + shift; }
    };
}"""


class Wrong(Exception):
    """A screen that is not the one asked for."""


class Handler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()

    def log_message(self, *args):
        pass


def settle(page, seconds=1.5):
    """A moment for the screen to settle (Aurore's animations, a toast), and
    as long again as Aurore still holds the input. Then a few frames, not a
    time: a slow machine of the CI takes most of a second to draw one."""
    time.sleep(seconds)
    waited(page, lambda p: not p.evaluate("Module.ccall('pulka_web_busy', 'number', [], [])"))
    page.evaluate("""async () => {
        for (let n = 0; n < 4; n++) await new Promise((done) => requestAnimationFrame(done));
    }""")


def logged(page, text, seconds):
    end = time.time() + seconds
    while time.time() < end:
        if page.evaluate("(t) => logLines.some(([line]) => line.includes(t))", text):
            return True
        time.sleep(0.25)
    return False


def waited(page, there, seconds=ANSWER_S):
    """Waits for `there(page)`, and says whether it came."""
    end = time.time() + seconds
    while not there(page):
        if time.time() > end:
            return False
        time.sleep(0.25)
    return True


def version():
    """The last release's, for the header's badge; "dev" before the first one."""
    with open(".release-please-manifest.json", encoding="utf-8") as f:
        last = json.load(f)["."]
    return "dev" if last == "0.0.0" else last


def pixels(page, points):
    """The colours of the canvas at `points`, (x, y) each."""
    return page.evaluate("""(points) => {
        const c = document.createElement('canvas');
        c.width = 1280;
        c.height = 720;
        const g = c.getContext('2d');
        g.drawImage(canvas, 0, 0, 1280, 720);
        return points.map(([x, y]) => Array.from(g.getImageData(x, y, 1, 1).data.slice(0, 3)));
    }""", [list(p) for p in points])


def apart(a, b):
    return sum(abs(x - y) for x, y in zip(a, b))


def journalled(page, text, seconds=60):
    """Waits for `text` in this start's session journal, and says whether it came.
    A slow machine of the CI draws a frame in seconds."""
    return waited(page, lambda p: p.evaluate("""(t) => {
        const dir = '/pulka_data/logs/sessions/';
        let files = [];
        try { files = Module.FS.readdir(dir).filter((f) => f.startsWith('session_')); } catch { return false; }
        return files.some((f) => Module.FS.readFile(dir + f, { encoding: 'utf8' }).includes(t));
    }""", text), seconds)


def journal_count(page, text):
    """How many lines of this start's session journal say `text`."""
    return page.evaluate("""(t) => {
        const dir = '/pulka_data/logs/sessions/';
        try {
            return Module.FS.readdir(dir).filter((f) => f.startsWith('session_'))
                .reduce((n, f) => n + Module.FS.readFile(dir + f, { encoding: 'utf8' }).split(t).length - 1, 0);
        } catch { return 0; }
    }""", text)


def reach(page, steps, text, name):
    """Plays `steps`, then waits for the journal to say `text`: screen `name` is up."""
    press(page, steps)
    if not journalled(page, text):
        raise Wrong(f"{name}: the journal does not say {text!r}")


def sheet(page, edges, seconds=ANSWER_S):
    """Waits for the sheet whose top and bottom are at `edges`, and says
    whether it came: not the box that waits for the server, which A closes,
    nor a sheet with fewer lines, which is shorter. Read to the right of the
    covers: under the veil, one can be nearly the dark theme's sheet."""
    top, bottom = edges
    end = time.time() + seconds
    while True:
        above, head, foot, below = pixels(page, [(1040, y) for y in (top - 6, top + 6, bottom - 6, bottom + 6)])
        if apart(above, head) > 15 and apart(foot, below) > 15 and apart(head, foot) <= 15:
            return True
        if time.time() > end:
            return False
        time.sleep(0.25)


def ringed(page, spot):
    """Whether the focus is on the button or the cover whose ring passes at `spot`."""
    outside, ring = pixels(page, spot)
    return apart(outside, ring) > 150


def saves_listed(page):
    """Whether the list of the games with a save is up, on the screen's right."""
    outside, inside, below = pixels(page, [(780, 630), (820, 630), (820, 660)])
    return apart(outside, inside) > 15 and apart(inside, below) > 15


def asked(page):
    """Whether a question is up: a box in the middle, whatever its height."""
    outside, inside, end, beyond = pixels(page, [(x, 360) for x in (270, 290, 990, 1010)])
    return apart(outside, inside) > 15 and apart(end, beyond) > 15


def come(page, share):
    """Whether the first download has come at least that far, and not whole: its
    line in its colour up to there, in another one at its end."""
    left, right, y = WAY
    start, there, end = pixels(page, [(left + 4, y), (left + (right - left) * share, y), (right - 4, y)])
    return apart(start, there) <= 15 and apart(start, end) > 15


def signing_in(page):
    """Whether the sign-in is up, its card on the left and no question over it."""
    ground, card = pixels(page, [(60, 360), (90, 360)])
    return apart(ground, card) > 15 and not asked(page)


def start(browser, base, lang, theme, more, frozen):
    """The simulator's page, its first screen up."""
    context = browser.new_context(viewport={"width": 1600, "height": 1000}, locale=lang, timezone_id="UTC",
                                  bypass_csp=True)
    page = context.new_page()
    if frozen:
        # The footer's clock follows the browser's.
        page.add_init_script(f"({SET_CLOCK})({NOW * 1000})")
    page.goto(f"{base}?{FIXED}&version={version()}:&lang={lang}&theme={theme}&{more}")
    page.wait_for_function("document.body && document.body.dataset.pulka === 'ready'", timeout=START_S * 1000)
    time.sleep(2)   # the catalogue and its icons, from the demo server
    return page


def cut(page, box):
    """A part of the canvas, as a WebP."""
    data = page.evaluate("""([x, y, w, h]) => {
        const c = document.createElement('canvas');
        c.width = w;
        c.height = h;
        c.getContext('2d').drawImage(canvas, x, y, w, h, 0, 0, w, h);
        return c.toDataURL('image/webp', 0.9);
    }""", list(box))
    return base64.b64decode(data.split(",", 1)[1])


def press(page, steps):
    page.evaluate("(s) => runSteps(s)", steps)


def queue(page):
    """From Home to the Downloads, four games asked for on the way."""
    reach(page, "r.r", "place 'catalogue'", "downloads")
    settle(page)
    reach(page, site_shots.QUEUE, "place 'downloads'", "downloads")


def open_sign_in(page):
    # The server's answer brings the question: pressed before it, the
    # keys go to the screen under it, and it comes over the sign-in.
    if not waited(page, asked):
        raise Wrong("sign_in: no question to sign in")
    settle(page, 0.8)
    press(page, "right.a")
    if not waited(page, signing_in, 20):
        raise Wrong("sign_in: not the sign-in's screen")


def film(browser, base, lang, theme, out):
    """The clips in `lang` and `theme` (site_shots.CLIPS)."""
    sys.path.append(os.path.join("library", "boreale-site", "tools"))
    import clips

    films = {}
    for name, more in (("paused", f"speed={CLIP_SPEED}"), ("sign_in", "tab=catalogue&sign_in=ok")):
        page = start(browser, base, lang, theme, more, frozen=name == "paused")
        try:
            if name == "paused":
                settle(page, 2)   # the servers' games
                queue(page)
                if not waited(page, lambda p: come(p, 0.35), 40):
                    raise Wrong("paused: the first download never got going")
                press(page, "x")
                settle(page, 4)
            else:
                open_sign_in(page)
            films[name] = clips.record(page, site_shots.CLIPS[name]["seconds"], site_shots.CLIPS[name]["steps"])
        finally:
            page.context.close()
    for name, frames in films.items():
        for phone, box in enumerate(site_shots.SCREENS[name]):
            clips.write(site_shots.played(name, frames), os.path.join(out, lang, site_shots.file(name, theme, bool(phone), clip=True)),
                        box[2:], [(0, box)])
    print(f"site screenshots: {lang} {theme}: {', '.join(films)} filmed", flush=True)


def keep_wrong(page, lang, theme):
    """The page as it is and its log, for the wrong screen a machine of the CI saw."""
    os.makedirs(WRONG, exist_ok=True)
    name = os.path.join(WRONG, f"{lang}-{theme}-{int(time.time())}")
    page.screenshot(path=name + ".png", timeout=120000)
    with open(name + ".log", "w", encoding="utf-8") as f:
        f.write("\n".join(page.evaluate("logLines.map(([line]) => line)")) + "\n")
        # And the session journals, where reach() looks.
        f.write(page.evaluate("""() => {
            const dir = '/pulka_data/logs/sessions/';
            try {
                return Module.FS.readdir(dir).filter((f) => f.startsWith('session_'))
                    .map((f) => `== ${f}\\n${Module.FS.readFile(dir + f, { encoding: 'utf8' })}`).join('\\n');
            } catch (e) { return `no session journal: ${e}`; }
        }""") + "\n")


def take(browser, base, lang, theme, out):
    """The screens in `lang` and `theme`, all of them or an exception."""
    shots = {}

    def shot(page, name, seconds=1.5):
        settle(page, seconds)
        for phone, box in enumerate(site_shots.SCREENS[name]):
            shots[site_shots.file(name, theme, bool(phone))] = cut(page, box)

    page = start(browser, base, lang, theme, f"speed={SPEED}", frozen=True)
    try:
        reach(page, "r", "place 'library'", "library")
        shot(page, "library")
        # The Preferences, from the menu of what is not named at the top.
        reach(page, "plus.w10.down*3.a", "ui tab tab/preferences shown", "preferences")
        shot(page, "preferences")
        press(page, "b")   # back to the menu, which stayed under them
        settle(page)
        press(page, "b")
        settle(page)
        reach(page, "r", "place 'catalogue'", "catalogue")
        settle(page)
        press(page, "up")   # the servers' button
        if not waited(page, lambda p: ringed(p, SERVERS_RING)):
            raise Wrong("saves: the servers' button without the focus")
        # The server's menu, its line about the saves, then the third game that has some;
        # back to the menu's button. The menu does not change while it is open: on a slow
        # machine, opened again until the server has answered.
        end = time.time() + ANSWER_S
        press(page, "a")
        settle(page, 1)   # open, before it is judged: closed too early, it never would be
        while not sheet(page, SERVER_MENU, 2):
            if time.time() > end:
                raise Wrong("saves: the server's menu without them")
            press(page, "b")
            settle(page, 1)
            press(page, "a")
            settle(page, 1)
        settle(page, 0.8)
        # Counted from the end, where the list stops.
        press(page, "down*12.up*5.a")
        if not waited(page, saves_listed):
            raise Wrong("saves: not the list of the games with a save")
        settle(page, 0.8)
        press(page, "down*2.a")
        if not sheet(page, SAVES_SHEET):
            raise Wrong("saves: another game's")
        shot(page, "saves")
        press(page, "b")
        settle(page)
        # The focus is back on the servers' button or, on a slow machine of the CI, on the first
        # game (18 runs of 30): up goes to that button from there, and stays on it.
        press(page, "up")
        if not waited(page, lambda p: ringed(p, SERVERS_RING)):
            raise Wrong("catalogue: the servers' button without the focus")
        press(page, "down")
        if not waited(page, lambda p: ringed(p, FIRST_RING)):
            raise Wrong("catalogue: the first game without the focus")
        shot(page, "catalogue")
        reach(page, "right.a", f"shore page shown: {FENNEC}", "game_sheet")
        shot(page, "game_sheet", 2.5)
        # Back to the catalogue, on its first game for later, then Home and its games for tonight.
        press(page, "b")
        settle(page)
        press(page, "left")
        press(page, "b")
        settle(page)
        reach(page, "down", "shore: list 'tonight'", "home")
        shot(page, "home", 2.5)
        queue(page)
        # The toasts gone (3 s).
        settle(page, 4)
        if not waited(page, lambda p: come(p, 0.06)):
            raise Wrong("downloads: the first one never got going")
        shot(page, "downloads", 0)
        # All of them on pause, further on if the machine is fast enough: the progress moves by steps.
        waited(page, lambda p: come(p, 0.25), 30)
        reach(page, "x", "shore: pause all", "paused")
        shot(page, "paused", 4)
    except Wrong:
        keep_wrong(page, lang, theme)
        raise
    finally:
        page.context.close()

    page = start(browser, base, lang, theme, "tab=catalogue&sign_in=pending", frozen=False)
    try:
        open_sign_in(page)
        shot(page, "sign_in")
        if not signing_in(page):
            raise Wrong("sign_in: something came over it")
    except Wrong:
        keep_wrong(page, lang, theme)
        raise
    finally:
        page.context.close()

    # Two servers that both have a big package, in a start of their own: every other picture shows one server.
    page = start(browser, base, lang, theme, f"servers=together&speed={site_shots.TOGETHER_SPEED}", frozen=True)
    try:
        if not waited(page, lambda p: journal_count(p, "server read: ") >= 2):
            raise Wrong("together: the two servers never answered")
        settle(page)
        reach(page, "r.r", "place 'catalogue'", "together")
        settle(page)
        press(page, site_shots.PIXEL_PARADE)
        settle(page)
        # The second server is tried a few seconds into the download, which goes on meanwhile.
        reach(page, "x.w5.r", " at once", "together")
        shot(page, "together")
        if not come(page, 0.05):
            raise Wrong("together: the package came whole before its picture")
    except Wrong:
        keep_wrong(page, lang, theme)
        raise
    finally:
        page.context.close()

    # A server that lets its consoles give each other games: the two settings that are off until turned on, then the
    # screen of the direct link.
    page = start(browser, base, lang, theme, "tab=catalogue&mirrors=near", frozen=True)
    try:
        if not journalled(page, "permit: ", ANSWER_S):
            raise Wrong("nearby: no permit came with the games")
        settle(page)
        press(page, site_shots.TO_NEARBY)
        settle(page)
        reach(page, site_shots.TAKE_AND_LINK, "direct_link: false -> true", "nearby")
        shot(page, "nearby")
        reach(page, site_shots.TO_LINK, "direct_link screen opened", "link")
        shot(page, "link")
    except Wrong:
        keep_wrong(page, lang, theme)
        raise
    finally:
        page.context.close()

    # A server that stops answering once its games were read, and has mirrors.
    page = start(browser, base, lang, theme, "tab=catalogue&mirrors=on&away=now", frozen=True)
    try:
        if not journalled(page, "permit: ", ANSWER_S):
            raise Wrong("away: no permit came with the games")
        settle(page, 6)   # it answers nothing any more
        # Read again: the last line of what else there is, past the pills.
        press(page, "up*6.right*9.a")
        settle(page)
        reach(page, AWAY_READ, "a server does not answer: its games as last read", "away")
        shot(page, "away", 4)
    except Wrong:
        keep_wrong(page, lang, theme)
        raise
    finally:
        page.context.close()

    os.makedirs(os.path.join(out, lang), exist_ok=True)
    for name, data in shots.items():
        with open(os.path.join(out, lang, name), "wb") as f:
            f.write(data)
    print(f"site screenshots: {lang} {theme}: {len(shots)} pictures", flush=True)


def run(base, lang, theme, out, clips):
    """One language in one theme, in a Playwright and a browser of its own (a
    worker process): SwiftShader's GPU process can stop answering after a
    few starts in one browser. True when every screen was taken; a start that
    fails (a timeout, a browser gone, a wrong screen) is taken again."""
    for attempt in range(1, TRIES + 1):
        try:
            with sync_playwright() as p:
                browser = p.chromium.launch(
                    executable_path=chromium_path.executable(p),
                    args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--ignore-gpu-blocklist"])
                try:
                    (film if clips else take)(browser, base, lang, theme, out)
                    return True
                finally:
                    browser.close()
        except Exception as e:
            print(f"site screenshots: {lang} {theme}: {str(e).splitlines()[0]} (try {attempt} of {TRIES})", flush=True)
    return False


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) < 2:
        print(__doc__)
        return 2
    site, out = args[0], args[1]
    langs = args[2:] or sorted(os.path.basename(p)[:-5] for p in glob.glob("site/i18n/*.json"))
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Handler, directory=site))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    base = f"http://127.0.0.1:{server.server_address[1]}/"
    runs = [(lang, theme) for lang in langs for theme in site_shots.THEMES]
    for part, parts in (a[len("--part="):].split("/") for a in sys.argv if a.startswith("--part=")):
        runs = runs[int(part) - 1::int(parts)]
    jobs = max(1, int(os.environ.get("SITE_SCREENSHOT_JOBS") or os.cpu_count() or 1))
    # Spawned, not forked: a fork of this process would copy the server's thread.
    with concurrent.futures.ProcessPoolExecutor(min(jobs, len(runs)), mp_context=multiprocessing.get_context("spawn")) as pool:
        done = list(pool.map(run, *zip(*[(base, lang, theme, out, "--clips" in sys.argv) for lang, theme in runs])))
    failed = done.count(False)
    if "--png" in sys.argv and "en-US" in langs and not failed:
        from PIL import Image
        for name in site_shots.SCREENS:
            Image.open(os.path.join(out, "en-US", site_shots.file(name, "light"))).save(
                os.path.join("images", "screenshots", f"{name}.png"), optimize=True)
        print("site screenshots: images/screenshots/*.png written")
    server.shutdown()
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

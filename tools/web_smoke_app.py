"""Pulka's own part of the web simulator's smoke test
(library/boreale-kit/tools/web_smoke.py): its scenarios and values.

- every tab in turn, the demo server's Catalogue among them;
- a game of the demo server installed: its sheet, Install everything, its
  packages downloaded and installed, the game in the Library;
- a page without a library server (no_demo=1), and without Atmosphère;
- a live setting from the panel, without a restart;
- the look the page opens in and its places, and the tour by the sidebar.
"""
import time

from web_smoke import fail, log_text, open_page, scenario, shot, steps, wait_logged

# The same moment for every screen (Thursday 8 October 2026, 15:00 in Paris),
# the focus still, the header's badge on one build, the page in English.
# No network in a smoke run: the update check, the store's catalogue and the
# builds list would ask GitHub's real API, which answers 403 once a runner has
# used its 60 unauthenticated requests per hour. The scenarios go by the
# sidebar, Boréale's: the look the page starts in has its own (horizon).
FIXED = "lang=en-US&theme=light&now=1791471600&still_focus=1&version=1.0.0:1a2b3c4&latest=offline&store=offline&dev_builds=offline&look=boreale"
REPO = "boreale-labs/Pulka"
STEPS_TAB = "catalogue"
REPORT_HAS = ("/issues/new?", "rec%3D")
TRIES = ("paused", "sign_in", "saves", "tour")
TRY_PREFIX = "try"
TRY_ARGS = "&still_focus=1"
KEPT = (("/sd/config/boreale", "servers.json"),)
FIRST = ("tour", "tour_sidebar", "tabs")


def try_failure(page, name):
    if name == "tour" and "installed" not in log_text(page):
        return "no game installed on the way"


# desktop_smoke's tour of the tabs, each one in turn from the sidebar: the
# demo server's Catalogue on the way.
@scenario
def tabs(new_page):
    page = new_page()
    if open_page(page, FIXED, "tabs"):
        shot(page, "home")
        steps(page, "left")
        for name in ["library", "catalogue", "downloads", "connections", "preferences", "about"]:
            steps(page, "down")
            if name == "catalogue":
                time.sleep(2)   # its catalogue and icons, from the demo server
            shot(page, name)
        if page.evaluate("document.body.dataset.pulka") != "ready":
            fail("tabs: Pulka stopped on the way")
        else:
            print("ok   every tab")


# A game of the demo server installed: its sheet, Install everything, its
# two packages (the base game and an update) installed one after the
# other; then the Downloads tab and the game in the Library.
@scenario
def install(new_page):
    page = new_page()
    if not open_page(page, FIXED + "&tab=catalogue&speed=0", "install"):
        return
    time.sleep(2)   # the catalogue, from the demo server
    steps(page, "right.down.a")
    shot(page, "game_sheet")
    steps(page, "a")
    if not wait_logged(page, "downloads: Copper Canyon Rally · Update 1.1.0 installed", 30):
        fail("install: the game's packages were not installed")
        print(log_text(page)[-2000:])
        return
    steps(page, "b.left.down")
    shot(page, "downloads_done")
    steps(page, "up*2")
    shot(page, "library_installed")
    print("ok   a game installed from the demo server")


@scenario
def no_server(new_page):
    page = new_page()
    if open_page(page, FIXED + "&no_demo=1&tab=catalogue", "no_server"):
        shot(page, "no_server")
        print("ok   no_server")


@scenario
def no_cfw(new_page):
    page = new_page()
    if open_page(page, FIXED + "&no_cfw=1", "no_cfw"):
        shot(page, "no_cfw")
        print("ok   no_cfw")


# A live setting from the panel (its group folded until then): no reload,
# the URL and the log follow. The CJK font, after the start in English.
@scenario
def live(new_page):
    page = new_page()
    if open_page(page, FIXED, "live"):
        page.evaluate("window.notReloaded = true")
        page.click("#panel-toggle")
        page.evaluate("document.querySelector('[data-group=library]').open = true")
        page.fill("[data-name=speed]", "16")
        page.click("#apply")
        if not wait_logged(page, "live: speed=16", 5) or not page.evaluate("window.notReloaded === true"):
            fail("live: speed from the panel did not reach Pulka without a restart")
        elif "speed=16" not in page.url:
            fail(f"live: the URL does not say speed=16 ({page.url})")
        else:
            print("ok   live setting from the panel")
        if not wait_logged(page, "Using zh-Hans font", 30):
            fail("cjk: the font was not added after the start")
        else:
            print("ok   CJK font added after the start")


# The page as a visitor opens it, in the look it starts with (Horizon,
# web/params.json's `look`), and its four places.
@scenario
def horizon(new_page):
    page = new_page()
    if not open_page(page, FIXED.replace("&look=boreale", ""), "horizon"):
        return
    time.sleep(3)   # the demo server's games and their pictures
    shot(page, "horizon_home")
    look = page.evaluate("JSON.parse(Module.FS.readFile('/pulka_data/config.json', { encoding: 'utf8' })).look_extra?.values?.['kit/appearance']")
    if look != "horizon":
        fail(f"horizon: Pulka started in {look}")
    for name in ("library", "catalogue", "downloads"):
        steps(page, "r")
        shot(page, f"horizon_{name}")
    print("ok   horizon")


# The tour by the sidebar's tabs.
@scenario
def tour_sidebar(new_page):
    page = new_page()
    if open_page(page, FIXED + "&tour=1", "tour_sidebar"):
        if not wait_logged(page, "steps: done", 120) or "installed" not in log_text(page):
            fail("tour_sidebar: it did not play to its end, a game installed on the way")
        else:
            print("ok   tour by the sidebar")



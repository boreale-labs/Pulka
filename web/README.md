# The web simulator

The desktop simulator (`make desktop`, `source/sim/`), compiled with
[Emscripten](https://emscripten.org) for a browser: the real Aurore UI
against a simulated console and a demo library server, to click through a
change, try a state or show a screen without a build on the console.
Over the drawn landscape of the website: the console on the lake, what to
try first under it, the settings out of the way until asked for.

The page's look is boreale-site's, shared with PlayGuard's simulator and
Aurore's demo and copied by CMake from the submodule `library/boreale-site`:
`simulator/simulator.css` (both themes, a phone held either way),
`simulator/sites.js` with `sites.json` (the menu of Boréale's sites and the
words these pages share, in the 15 languages: nothing to add here when a site
is), `boreale.css` and `boreale.js`, the `fonts/` (Sora, Figtree, JetBrains
Mono, the 15 flags cut out of Twemoji's, CC-BY 4.0, and their licences, so
that Windows shows the flags too), the sites' `marks/` and the `landscape/`;
`branding/mark.svg` is Pulka's. The language menu lists the 15 languages,
each with its flag, the page's marked (Esc or a click elsewhere closes it,
the focus back on the button; ↓ on the button opens it at the language in
use, the arrows, Home and End move through it); the kit's `simulator.js` builds it.

## The demo library server

A browser cannot reach a library server without its CORS headers, nor speak
plain TCP: every request is answered as a console without a connection
(`source/sim/web_http.cpp`), but those to `https://demo.pulka.example`,
a server packaged with the page (`/app/samples/demo`), and those to the
services that tell about games, answered about the demo's
(`source/sim/sim_demo_http.cpp`): nothing real is fetched. The desktop
simulator has the same demo, read from `build-desktop/demo/`
([docs/contributing/simulator.md](../docs/contributing/simulator.md)). All of it is made from one table, `tools/web_demo_games.json`: 28
made-up games like today's best known ones (an open world, a kart race,
monsters to collect, a village to live in…), of made-up series and studios,
none of a real game's names, characters or pictures. 24 are on the server,
4 are only coming out.

- **The catalogue**, the server's apps as a Lantern server lists them (`lantern/apps.json`), some with updates
  and add-ons, two as an NSZ.
- **The title sheets**, what the server says of each game it serves (`lantern/titles/<id>.json`, answered at
  `/titles?ids=`): its banner (`banners/`), short text, age ratings, players and languages; the apps carry
  a version name and, for a base game, the room it takes once installed. One game (`"nlib": false` in the table)
  has no Nlib API answer, so its page is made of the sheet alone.
- **The homebrew sources**, made by `tools/web_demo_sources.py` in Bivouac's open format: Bivouac itself (`sources/bivouac/`,
  answered at its real address) with fourteen made-up homebrews, one for each thing a page can say (a risk of each kind, a module,
  an update, one that ended and what replaces it, a `.7z`), and *The makers' club* (`sources/makers/`), to add by hand at
  `homebrew.example.org`.
- **The packages**, made by `tools/web_demo.cpp` with the install suites'
  builders (`tests/install/packages.hpp`): encrypted with the host tests'
  keys, which the simulated console takes (`source/sim/sim_install.cpp`).
  One is 2 MB, for two servers to give at once (`servers=together`): `together.nsp`, next to the page,
  fetched for that setting alone. The others are small (what they install is a stand-in), served at `speed=` KB/s (96 by
  default, `PULKA_SIM_SPEED`; `0`: at once) so a download is seen going,
  byte ranges and resumes included: the downloads' queue, its split
  connections and its fetching ahead work on them as on a real server.
- **The pictures**, drawn the same at every build by `tools/web_demo_art.py`.
  - What they show: each game's icon (256 × 256), banner (854 × 480) and
    screenshots (1280 × 720). Each is a scene of its kind in its colours
    (islands in the sky, a kart track, a harbour village…), drawn as key art
    is: a sky, far shapes lost in the haze, a lit subject, light and grain
    over it all.
  - The icon is framed on its subject, with its name over it in Sora as a
    game's logo would be; a series' name sits above in a badge.
  - The screenshots carry a head-up display of their kind of game: hearts
    and a map, a race's place and lap, a battle's cards, a farm's day…
  - How: the scenes are SVG (`library/boreale-kit/tools/art_scenes.py`), rendered in
    Chromium through Playwright, then saved as JPEG with Pillow.
    `make web ART_PYTHON=…` picks the Python that has both;
    `CHROMIUM=…` uses another Chromium than Playwright's.
- **Nlib API's answers** (`https://api.nlib.cc/nx/…`, `nlib/`): each game's
  details in English and French (studio, release, genres, players,
  description), its icon, banner and screenshots, so a game's page is full.
- **A title database** (NXMeta's index, `https://nx-meta.nlib.cc/index.json`,
  `titledb/`): every game's name, studio and release, the coming ones among
  them, fetched once at the first start, so Home has its games coming soon.
- **Atlas' files** (`https://cdn.jsdelivr.net/gh/boreale-labs/Atlas@data/`,
  `insights/`; the Switch's in `platforms/switch/`, as Atlas publishes them: `popular.json`, `games.json`, `similar.json` and
  `editions.json`, schema 1, a few games with an IGDB players' rating and one
  edition (*Summit Ascent: Deluxe Edition*),
  made on the day of the build, newer than the files Pulka ships; it ships no `similar.json`, so these are the demo's only similar games): Home
  ranks, recommends and groups the demo's games by their series and
  studios, each recommendation with its reason, and a game's page lists the
  ones like it. With them (`tools/web_demo_art.py`),
  `insights/changes.json`, what Atlas' last run would have changed: the
  wishlist's *Moonlit Meadows* out on the day of the build, *Turbo Kart
  Rumble* new (of a series the console has a game of), the wishlist's *Sky
  Kingdom: Echoes Below* read much more lately, so the bell says them.
  And `insights/index.json`, every one of those files with its size and
  short hash, as Atlas publishes it, so Pulka downloads again
  only the ones that changed.

The dates the table gives in `days` are counted from the day of the build:
the month's releases and the coming ones stay so for the weeks after it.

On a first start Pulka adds the server to `sd/config/boreale/servers.json` itself
(`no_demo=1`, `PULKA_SIM_NO_DEMO`: none, a console with no server yet),
with sys-patch on the simulated SD card, as a console that installs games
has. The page sets `PULKA_SIM_SIGNED=1`: the demo's packages, signed
with the test key, are taken as Nintendo's (`signed=0`: each install asks
first, as an unsigned package does). Six of its games are on the console
from that first start, played (`source/sim/sim_play.cpp`), three on its
wishlist, so Home has every row: Pulka puts their content meta
records, names and icons and the wishlist (`console/` of the demo) on the
simulated console as it starts, and fetches the title database
(`source/sim/sim_demo_seed.cpp`).

## The page

- **The settings are in the URL**, each `PULKA_SIM_*` variable by its name
  in lower case without the prefix: `?applet=1&fw=20.5.0` is
  `PULKA_SIM_APPLET=1 PULKA_SIM_FW=20.5.0`
  ([docs/contributing/simulator.md](../docs/contributing/simulator.md) says what
  each one simulates). `tab` is not a variable but the first tab (`library`,
  `catalogue`, `preferences`, `about`; Home when unset), written into the simulated `config.json` before
  Pulka starts. A variable the panel does not know (one a newer build
  reads) still reaches Pulka.
- **The language** is the browser's, if the console has it (`fr-CA` for a
  Canadian browser, `es-419` for a Mexican one, `zh-Hant` for Taiwan…; else
  English), unless the URL says `lang=` or the header's language menu picks
  another (each language a link to the page with the same settings in it,
  which reloads it).
  The page is in the 15 languages of the console, and Pulka always
  starts in the page's.
- **What to try first**, under the screen: `params.json`'s `try`, each a set
  of variables and the steps that open it (`rec`), with its two texts in
  `i18n/` (`try_<id>`, `try_<id>_text`): a download resumed, a sign-in with a
  phone, the saves on the server, the tour.
- **The look** (`look=`: `horizon`, `boreale`) is Horizon unless the URL
  says otherwise (`default` in `params.json`), written into the simulated
  `config.json` as Pulka keeps it (`look_extra`). With *Keep the state*, the
  look chosen in Pulka stays. A console with no server yet (`no_demo=1`) asks
  for its look first, as a new install does, unless the URL names one or
  replays steps (`rec`, `tour`).
- **The theme** is *Auto* by default, the browser's. The header's menu
  chooses *Light* or *Dark* instead (kept for the next visits, and put in the
  URL), and `theme=` in the URL wins over both.
  Pulka reads it at start-up: when the system's changes while it runs,
  under *Auto*, the page offers to restart Pulka with it.
- **The side panel**, closed until **Settings** opens it (kept for the next
  visits), shows the variables and changes them; **Apply** reloads
  the page with the new URL, so Pulka starts again from a fresh state, and
  **Copy link** gives a link that opens that state. **Presets** set common
  states in one go (a slow network, the SD card full, no server yet…).
- **Live settings**: the variables Pulka reads at each use (`live` in
  `params.json`: the demo server's speed, the free space, the update
  check's answers…) change without a restart when **Apply** changes nothing
  else (`pulka_web_setenv()`, `source/sim/web_page.cpp`, kept by
  `core/sim_env.h` under a lock).
- **Keep the state** (`keep=1`): Pulka's data folder (`pulka_data`:
  its settings, servers, downloads, and what the simulated console has
  installed) is kept in the browser's IndexedDB, written every 3 s and when
  the page is left: in a database of each deployment's own, by the page's
  folder (a release's, main's, a pull request's), so that one never reads
  another's files. The console settings of the panel then count for a
  first start only; **Forget the kept state** starts over.
- **Controls**: the arrows, Enter (Ⓐ) and Esc (Ⓑ) reach SDL directly; the
  page presses the other buttons by what the key says: X, Y, L, R, Shift+L
  (ZL), Shift+R (ZR), + or P, − or M, Backspace (Ⓑ). A click is a touch.
  **Pad** shows an on-screen controller (by default on a touch screen):
  under the screen in portrait, on either side of it in landscape. **Full
  screen** shows only the screen and the pad. Added to a phone's home screen,
  it is "Pulka" in a window of its own; the icons (`images/`) come
  from Boréale's brand kit.
- **Screenshot** saves the screen as it is (1280×720); **Record** saves a
  video of it (WebM) until **Stop**; **Log** shows what Pulka logs.
- **Steps**: from the first screen on, the page notes each button pressed,
  each touch and each live change, with the time between. **Steps link**
  gives a link with the settings Pulka started with and those steps
  (`rec=`); a page opening it replays them. A step is a button (`up`,
  `down`, `left`, `right`, `a`, `b`, `x`, `y`, `l`, `r`, `zl`, `zr`, `plus`,
  `minus`; `down*3` three times), `wN` (wait N tenths of a second), `tX,Y` (a
  touch, in 1280×720), `s:name=value` (a live setting) or `say:key` (a line
  of the tour); `runSteps()` plays them for the smoke test.
- **Tour** (`tour=1`): Horizon's Home, Library and Catalogue, a game's page and its install,
  the Downloads and the Preferences, a line above the screen for each, in the
  page's language; the sidebar's tabs with `look=boreale` (`TOUR`,
  `TOUR_SIDEBAR` in the kit's `simulator.js`).
- **Report a problem** opens a new issue with the steps link, the build,
  the browser and the end of the log (as much as a URL takes). Until
  Pulka has a release and its issues, the button says "soon" and does
  nothing (`REPORTS` in the kit's `simulator.js`), like the site's footer.
- `<body data-pulka>` says where Pulka is: `loading`, `running`,
  `ready` (its first screen is up, `start-up: first screen ready` in its
  log), `error`.

## How it is built

`make web` (needs Emscripten's `emcmake` on the `PATH`: `source
<emsdk>/emsdk_env.sh`, and libzstd and zlib for the demo server's packages)
builds `build-web/simulator/`; `make web-serve` serves it at
<http://localhost:8000>.

- `tools/web_demo.cpp`, built and run on the host first: the demo server's
  files in `build-web/demo/`.
- `CMakeLists.txt`, under `emcmake` (`PULKA_WEB`): the desktop build on
  Aurore's SDL3 platform with OpenGL ES 3, which Emscripten maps to WebGL 2;
  SDL3 and zlib from Emscripten's ports; zstd's decompressor from its
  release's sources (`FetchContent`, its hash pinned: Emscripten has no port
  of it); no libcurl (`source/sim/web_http.cpp` instead); the resources
  packaged at `/app/resources` and the demo server at `/app/samples/demo`
  (`pulka.data`); a pool of 16 threads started with the page (a thread
  asked for later waits for the browser, which a busy main thread never
  lets it have); IDBFS for *Keep the state*; `source/sim/web_page.cpp`, what
  the page calls while Pulka runs (`ccall`).
- `source/main.cpp`: in a browser a frame must hand the thread back to the
  page, so the main loop is `emscripten_set_main_loop`.
- Aurore (`library/aurore`) runs in a browser: no SDL haptic, a window fixed
  at the console's 1280×720 (the page scales the canvas),
  `aurore_web_button()`, which the page calls to press a button, and the CJK
  font below as Aurore's fallback when it is there at start-up.
- **Japanese, Korean and Chinese**: a browser has no system font for
  Aurore to fall back on. The web build cuts the characters those four
  languages' catalogs use (Pulka's, the kit's and Aurore's, for the theme names) out
  of Noto Sans CJK (SIL Open Font License,
  `library/boreale-kit/tools/web_cjk_font.py`, which needs fontTools) into `cjk.otf`, served next
  to the page: in those four languages the page fetches it before Pulka
  starts; in the others, once Pulka runs, behind the Latin font
  (`pulka_web_cjk_font()`). It takes
  `/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc` (Debian and
  Ubuntu's `fonts-noto-cjk`), or `-DPULKA_WEB_CJK_FONT=<file>`; without
  one, the build goes on with a warning and those languages show boxes.
- The page: `index.html` and `app.js` (what is Pulka's: its names, settings and steps); the kit's (`library/boreale-kit/web/`) `simulator.js` and `sim_logic.js`,
  what of it touches neither the page nor Pulka (the languages, the URL,
  the variables, the steps' format), tested with Node (`node --test
  tests/web_page/*.test.js`, CI); `params.json`, the panel's entries;
  `i18n/<language>.json`, its texts (`en-US.json` the reference).
  `library/boreale-kit/tools/check_web_params.py` (CI) fails when a `PULKA_SIM_*` variable
  read in `source/` (or by Aurore's Cadran) has no entry, an entry no longer
  matches a variable, a language of the console has no catalog, or English
  lacks a text.
- **Threads need a cross-origin isolated page** (the COOP / COEP headers).
  GitHub Pages cannot send them, so the kit's `sw.js` adds them from a service worker,
  which reloads the page once on the first visit. `serve.py` sends them
  itself.
- **The next visits, and offline**: `sw.js` keeps Pulka's files
  (`pulka.js`, `.wasm`, `.data`, `cjk.otf`, asked for with the commit in
  their URL) once fetched, and takes them from its cache from then on.
  `manifest.webmanifest` makes it installable as an app.
- **A Content-Security-Policy** (`index.html`'s `<meta>`): only the page's
  own files, no inline script or style; `'wasm-unsafe-eval'` compiles
  Pulka and `blob:` workers are Emscripten's threads.
- **The audience**: the published page (on the site, not a pull request's
  preview) gets Umami's tracker, the website's (boreale-site's,
  `../assets/umami.js`, `library/boreale-kit/tools/simulator_audience.py` in CI's `web`
  workflow), which counts each visit on the site's address alone, without
  cookie; its policy then lets the page send to `gateway.umami.is`. It
  also counts what is done here, `sim` and a word: `started`, `played` (the
  first press), `tour`, `tour finished`, a preset or a scene to try, a
  tool, the theme (`data-audience` in `index.html`, `borealeCount()` in
  the kit's `simulator.js`); never a setting's value, the log or a steps link. The
  sites menu links to the privacy and legal notice (boreale.dev's).
  Its links to our other sites carry `utm_source=pulka&utm_medium=nav`
  (`SITE_TAGS`), for Umami's *UTM* report; a visit's own tags stay out of
  the links the page makes (`toQuery()`), so a shared link does not carry them.
- **The smoke test** (the kit's `web_smoke.py`, with `tools/web_smoke_app.py` for what is Pulka's; CI's `web` workflow): the build
  in headless Chromium (Playwright, WebGL 2 from SwiftShader) must reach its
  first screen in each kind of start, open in Horizon and go through its
  places, play what to try first, go through every tab of the sidebar,
  install a game of the demo server, take a live setting without a restart,
  replay a steps link, play both tours, add the CJK font after the start, keep its data
  folder across a reload with `keep=1`, fit a phone, and, served without the
  headers as GitHub Pages does, be isolated by `sw.js`, keep Pulka's
  files and start offline. A page error fails it. Its scenarios run a few at
  once (`WEB_SMOKE_JOBS`); `WEB_SMOKE_ONLY=tour,keep` runs some of them.
  Locally, after `make web`: `python3 library/boreale-kit/tools/web_smoke.py build-web/simulator
  build-web/shots` (with `pip install playwright` and `playwright install
  chromium`).

CI (`.github/workflows/web.yml`, called by `build.yml` for a pull request,
so that `ci-ok` waits for it) builds it for main and for each pull request, runs the smoke test and keeps the simulator and its screens as the
run's artifacts.

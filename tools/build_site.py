#!/usr/bin/env python3
"""Builds Pulka's website (site/README.md) into <out-dir>: a home page and
the documentation (docs/*.md, docs/<language>/*.md) in each language the site
has texts for (site/i18n/<language>.json, of the console's 15), English at the
root and the others in /<language>/.

- The home page's texts are site/i18n/<language>.json (en-US.json the
  reference; a text missing elsewhere is shown in English). `{{app:<key>}}`
  in them is the app's own text for that key, in that language
  (resources/i18n/<language>/pulka.json), so a menu named on the site is
  named as on the console; `{{version}}` the latest release
  (.release-please-manifest.json).
- The documentation is the Markdown of docs/: a language reads
  docs/<language>/ where it has the page (Canadian French reads docs/fr/),
  else the English one, with a note saying so. A translation starts with
  `<!-- translated from docs/<page>.md, sha256 <12 hex> -->`
  (library/boreale-site/tools/doc_stamp.py writes it): when the English page no longer has that
  hash, the page says that the English one has changed since. Links between the docs and to the README become the
  site's pages; other files of the repository link to GitHub.
- The screenshots are the console's in each language and theme when
  SITE_SCREENSHOTS names the folder tools/site_screenshots.py wrote them to
  (CI), else the English ones of images/screenshots/, in the light theme.
- For search engines and AI assistants: absolute links (SITE_URL, the site's
  address), a sitemap (and robots.txt at a domain's root), structured data (JSON-LD), and each page of the
  documentation in Markdown next to it, listed in llms.txt (llms-full.txt has
  them all in one file). SITE_NOINDEX=1 keeps a pull request's preview out of
  search engines.
- The simulator (web/README.md) is not built here: the deployment
  (.github/workflows/pages.yml) puts it in /simulator/.

What the apps' sites share (the languages, the documentation in two versions,
the changelog, search, llms.txt) is boreale_site/product.py; here, what
Pulka's alone has.

Usage: tools/build_site.py <out-dir> [repo-root]          (needs Python-Markdown)
"""
import functools
import gzip
import html
import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "library", "boreale-site"))
from boreale_site import folder as lang_dir, landscape, product  # noqa: E402

import site_scene  # noqa: E402
import site_shots  # noqa: E402

REPO_URL = "https://github.com/boreale-labs/Pulka"
BRIDGE_URL = "https://bridge.lantern.boreale.dev/"
# The built simulator (CI's build-web/simulator), to say on its buttons how
# much it downloads; none for a local build.
SIMULATOR_DIR = os.environ.get("SITE_SIMULATOR", "")
# The home page's walk from the server to the console: its steps' screens, in order.
WAY = ["catalogue", "game_sheet", "downloads", "library"]
# What else it does, a line each, with the page of the documentation about it.
MORE = {"homebrew": "homebrew-sources", "sent": "servers", "wishes": "servers", "messages": "servers", "ha": "home-assistant", "apps": "getting-started", "look": "themes"}
FAQ = ["what", "own", "cfw", "switch2", "https", "maintenance", "line", "away", "consoles", "name"]
# Until the first release, where it stands: what works, what is under way
# and what comes next, as the README's warning says it.
ROADMAP = ["done", "now", "next"]


@functools.cache
def simulator_size():
    """What a first visit to the simulator downloads, compressed as GitHub
    Pages sends it (bytes; 0 without a built simulator): Pulka, its data
    and its script. The CJK font, for Japanese, Korean and Chinese only, is not
    counted."""
    total = 0
    for name in ("pulka.wasm", "pulka.data", "pulka.js"):
        path = os.path.join(SIMULATOR_DIR, name)
        if not SIMULATOR_DIR or not os.path.isfile(path):
            return 0
        with open(path, "rb") as f:
            total += len(gzip.compress(f.read(), 6))
    return total


class Pulka(product.Product):
    key, name, repo_url = "pulka", "Pulka", REPO_URL
    # The documentation, in the sidebar's order.
    docs = [("getting-started", "guide"), ("servers", "guide"), ("homebrew-sources", "guide"), ("downloads", "guide"), ("home-assistant", "guide"), ("themes", "guide"),
            ("troubleshooting", "guide"),
            ("config", "reference")]
    faq = FAQ
    simulator_url = "https://pulka.boreale.dev/simulator/"
    atom_subtitle = "Your game library, on a Nintendo Switch with Atmosphère"
    # The console's screens tools/site_screenshots.py takes in each language.
    localized_shots = site_shots.SCREENS
    # A page's Markdown is main's, also where the page is the release's.
    markdown_follows_release = False
    application_subcategory = "Game library client"
    download_path = "/releases"
    home_body_class = "home"

    def home_title(self, t):
        """Names the console, which the tagline does not: people search for it."""
        return f"{self.name} · Nintendo Switch — {t('tagline', escape=False)}"

    # ---- The console's screens.

    def screenshot(self, lang, name, theme="light", phone=False):
        """The screenshot `name` under assets/: the console's in `lang` and
    `theme` when SITE_SCREENSHOTS has it, else the English one of
    images/screenshots/, whole and in the light theme."""
        file = site_shots.file(name, theme, phone)
        if self.screenshot_dir and os.path.exists(os.path.join(self.screenshot_dir, lang, file)):
            return f"images/screenshots/{lang}/{file}"
        return f"images/screenshots/{name}.png"

    def shot(self, t, lang, to_root, name, assets, **options):
        """A screen of the console in the page, in the visitor's theme, a phone's
    own cut of it, the way to it in the simulator and, for the ones filmed, the
    clip of it in use (tools/site_shots.py). landscape.shot()'s options."""
        def address(theme, phone=False):
            path = self.screenshot(lang, name, theme, phone)
            assets.add(path)
            return f"{to_root}assets/{path}"

        localized = address("light").endswith(".webp")   # else the repository's only picture of it
        return landscape.shot(
            address("light"), t(f"shot_{name}_alt", escape=False), *site_shots.size(name),
            dark=address("dark") if localized else None,
            phone=(address("light", True), address("dark", True), *site_shots.size(name, True)) if localized else None,
            clip=[f"{to_root}assets/clips/{lang}/{site_shots.file(name, theme, phone, clip=True)}" for phone in (False, True) for theme in site_shots.THEMES]
            if localized and name in site_shots.CLIPS else None,
            live=f"{to_root}simulator/?lang={lang}&{site_shots.LIVE[name]}" if name in site_shots.LIVE else None,
            catalog={key: t(key) for key in ("shot_try", "shot_watch", "shot_stop")},
            **options)

    def themed(self, body, lang, to_root, assets):
        """The documentation's screenshots of the console, each in the visitor's theme."""
        def picture(m):
            light = m.group(1)
            dark = light.replace("-light.webp", "-dark.webp")
            assets.add(dark)
            return (f'<picture><source media="(prefers-color-scheme: dark)" srcset="{to_root}assets/{dark}">{m.group(0)}</picture>')
        return re.sub(rf'<img [^>]*src="{re.escape(to_root)}assets/(images/screenshots/{re.escape(lang)}/[\w-]+-light\.webp)"[^>]*>', picture, body)

    # ---- The home page.

    def try_button(self, t, lang, to_root):
        """The simulator, and what it downloads (site.js writes the size)."""
        weight = simulator_size()
        size = f' <span class="size" data-bytes="{weight}"></span>' if weight else ""
        return f'<a class="button primary" href="{to_root}simulator/?lang={lang}">{t("try")}{size}</a>'

    def home_hero(self, t, lang, to_root):
        """The home page's opening, and the place it stands over (tools/site_scene.py)."""
        return f"""    <section class="hero">
      <h1>{t('hero_title')}</h1>
      <p class="lede">{t('hero_text')}</p>
      <p class="actions">{self.try_button(t, lang, to_root)}
        <a class="button" href="#features">{t('hero_more')}</a>
        <small>{t('hero_simulator') if self.changelog_releases() else t('hero_soon')}</small></p>
    </section>
    {landscape.scene(site_scene.PLACE, t('scene_label', escape=False), ground=site_scene.GROUND)}
"""

    def home_install(self, t, home):
        """How to install the latest release; until there is one, where Pulka
    stands and how to follow it."""
        releases = self.changelog_releases()
        if releases:
            version, date, _ = releases[0]
            steps = landscape.steps((t(f"install_{n}"), t(f"install_{n}_text")) for n in (1, 2, 3))
            return f"""    <section id="install" class="section split">
      <div class="section-head"><h2>{t('install_title')}</h2><p>{t('install_text')}</p>
        <p class="actions"><a class="button" href="{REPO_URL}/releases/latest">{t('download')}</a>
          <a class="button" href="{home}docs/getting-started/">{t('install_guide')}</a>
          <small><a href="{home}changelog/#v{version}"><time class="release-date" datetime="{date}">{date}</time></a></small></p></div>
      {steps}
    </section>
"""
        road = "\n".join(f'        <li class="road-{step}"><strong>{t(f"roadmap_{step}")}</strong> <span>{t(f"roadmap_{step}_text")}</span></li>'
                         for step in ROADMAP)
        return f"""    <section id="install" class="section">
      <div class="split">
        <h2>{t('soon_title')}</h2>
        <div class="section-head"><p>{t('soon_text')}</p>
          <p class="actions"><a class="button" href="{REPO_URL}">{t('follow_cta')}</a>
            <a class="button feed" href="{self.url}releases.atom">{t('releases_feed')}</a></p></div>
      </div>
      <ol class="road">
{road}
      </ol>
    </section>
"""

    def home_body(self, t, lang, to_root, assets):
        """The home page under its opening: what to know first, the way of a game
    from the server to the console, what it does for you (a download that goes
    on, several servers, one's saves, an idea for tonight, the sign-in), what it works with,
    where it stands, the questions, and the way in again."""
        home = f"{to_root}{lang_dir(lang)}"
        picture = lambda name, **options: self.shot(t, lang, to_root, name, assets, **options)
        # The four screens, each with its step; site.js makes them one console,
        # each step its button, where there is room for it.
        way = "\n".join(f"""        <li>
          <div class="way-words"><h3>{t(f'way_{n}')}</h3><p>{t(f'way_{n}_text')}</p></div>
              {picture(name, frame='console')}
            </li>""" for n, name in enumerate(WAY, 1))
        servers = t("servers_text").replace("Lantern Bridge", f'<a href="{BRIDGE_URL}{lang_dir(lang)}">Lantern Bridge</a>', 1)
        more = landscape.rows([(f'<a href="{home}docs/{page_name}/">{t(f"more_{key}")}</a>', t(f"more_{key}_text"))
                              for key, page_name in MORE.items()], phone="swipe")
        questions = "\n".join(
            f'        <details id="faq-{q}"><summary>{t(f"faq_{q}_q")}</summary><p>{t(f"faq_{q}_a")}</p></details>' for q in FAQ)
        return f"""    <section class="section" aria-label="{t('facts_label')}">
      {landscape.facts((t(f"fact_{key}"), t(f"fact_{key}_text")) for key in ("needs", "games", "price"))}
        </section>

        <section id="features" class="section">
          <div class="section-head way-head"><h2>{t('way_title')}</h2><p>{t('way_text')}</p></div>
          <ol class="way" data-scrolls>
    {way}
          </ol>
        </section>

        <section class="section split flip middle">
          <div class="section-head"><h2>{t('resume_title')}</h2><p>{t('resume_text')}</p></div>
          {picture('paused')}
        </section>

        <section id="several" class="section">
          <div class="split middle">
            <div class="section-head"><h2>{t('several_title')}</h2><p>{t('several_text')}</p></div>
            {picture('together')}
          </div>
          {landscape.facts(((t(f"several_{key}"), t(f"several_{key}_text")) for key in ("stops", "off", "names")), phone="swipe")}
        </section>

        <section id="consoles" class="section">
          <div class="split flip middle">
            <div class="section-head"><h2>{t('between_title')}</h2><p>{t('between_text')}</p></div>
            {picture('link')}
          </div>
          {landscape.facts(((t(f"between_{key}"), t(f"between_{key}_text")) for key in ("near", "wire", "off")), phone="swipe")}
        </section>

        <section id="saves" class="section">
          <div class="split flip middle">
            <div class="section-head"><h2>{t('saves_title')}</h2><p>{t('saves_text')}</p></div>
            {picture('saves')}
          </div>
          {landscape.facts(((t(f"saves_{key}"), t(f"saves_{key}_text")) for key in ("keep", "back", "old", "card")), phone="swipe")}
        </section>

        <section class="section split middle">
          <div class="section-head"><h2>{t('stands_title')}</h2><p>{t('stands_text')}</p></div>
          {picture('home')}
        </section>

        <section class="section">
          <div class="split flip middle">
            <div class="section-head"><h2>{t('safe_title')}</h2><p>{t('safe_text')}</p></div>
            {picture('sign_in')}
          </div>
          <div class="guarantees">{landscape.rows(((t(f"safe_{key}"), t(f"safe_{key}_text")) for key in ("encrypted", "checked", "private")), phone="fold")}</div>
        </section>

        <section id="servers" class="section split">
          <div class="section-head"><h2>{t('servers_title')}</h2><p>{servers}</p>
            <p class="actions"><a class="button" href="{home}docs/servers/">{t('servers_guide')}</a></p></div>
          {landscape.rows([(t(f"servers_{key}"), t(f"servers_{key}_text")) for key in ("lantern", "others", "folders", "several")], phone="fold")}
        </section>

        <section class="section more">
          <h2>{t('more_title')}</h2>
          {more}
        </section>

    {self.home_install(t, home)}
        <section id="faq" class="section split">
          <h2>{t('faq_title')}</h2>
          <div class="questions">
    {questions}
          </div>
        </section>

        <div class="ground">
          <section class="section">
            <div class="section-head"><h2>{t('close_title')}</h2><p>{t('close_text')}</p></div>
            <p class="actions">{self.try_button(t, lang, to_root)}
              <a class="button" href="{home}docs/getting-started/">{t('close_docs')}</a></p>
          </section>
        </div>
    """

    def home_page(self, t, lang, to_root, assets):
        return self.home_body(t, lang, to_root, assets), self.home_hero(t, lang, to_root)

    def nav(self, t, lang, home, path):
        links = [("nav_features", f"{home}#features"), ("nav_servers", f"{home}#servers"),
                 ("nav_install" if self.changelog_releases() else "nav_status", f"{home}#install"),
                 ("nav_docs", f"{home}docs/getting-started/", {"aria-current": "page"} if path.startswith("docs/") else {})]
        return links, None

    # ---- What differs on every page.

    def report_bug(self, t):
        return t("report_bug_soon"), None

    def inner_hero(self, heading):
        return f"""    <section class="hero hero-inner">
      <h1>{html.escape(heading)}</h1>
    </section>
"""

    def lightbox_label(self):
        return "screens"

    def lightbox(self, t, body):
        """On every page."""
        return super().lightbox(t, 'class="shots"')

    def search_placeholder(self, t, lang):
        return html.escape(self.app_text(lang, "library/search"))

    def changelog_empty(self, t):
        return f'      <p>{t("soon_text")}</p>\n      <p class="actions"><a class="button" href="{REPO_URL}">{t("follow_cta")}</a></p>'

    def changelog_frame(self, content):
        return f"""    <section class="section narrow page">
      <article class="prose">
{content}
      </article>
    </section>
"""

    # ---- For search engines and AI assistants.

    def software_screenshots(self, lang):
        return [f"{self.url}assets/{self.screenshot(lang, s)}" for s in WAY]

    def software_features(self, t):
        return [t(f"{key}_text", escape=False) for key in ("way_1", "way_2", "way_3", "way_4", "resume", "saves", "stands", "safe")]

    def llms_intro(self, t, version):
        p = lambda key: t(key, escape=False)
        return [
            p("hero_text"), "",
            f"- {p('faq_own_a')}",
            f"- {p('faq_cfw_a')}",
            (f"- Latest release: {version} — {REPO_URL}/releases/latest (`pulka.zip`, to extract at the root of the SD card)."
             if self.changelog_releases() else f"- No release yet: {REPO_URL}/releases"),
            f"- Free software under the GNU GPL v3: {REPO_URL}",
            f"- Try it in a browser, against a simulated console and a demo library server: {self.url}simulator/",
            f"- The website in other languages: {self.llms_languages(t)}"
            if t.lang == "en-US" else f"- English: {self.url}llms.txt",
        ]


if __name__ == "__main__":
    sys.exit(Pulka(__doc__).main())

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

Usage: tools/build_site.py <out-dir> [repo-root]          (needs Python-Markdown)
"""
import functools
import gzip
import hashlib
import html
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import textwrap
from pathlib import Path
from urllib.parse import parse_qsl, urlencode, urlsplit

import markdown

# What Boréale's sites share (library/boreale-site, a submodule): the
# languages, the header's menus, the links out and their UTM tags, the
# audience (Umami), the common texts and assets.
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "library", "boreale-site"))
import boreale_site as boreale  # noqa: E402
from boreale_site import OG_LOCALES, folder as lang_dir, landscape  # noqa: E402

import site_scene  # noqa: E402
import site_shots  # noqa: E402

REPO_URL = "https://github.com/boreale-labs/Pulka"
BRIDGE_URL = "https://bridge.lantern.boreale.dev/"
# The site, by its entry in boreale-site's sites.json; its address (SITE_URL,
# https://pulka.boreale.dev/ by default) for the links that must be absolute
# (the canonical page, the other languages, the preview image, the sitemap,
# llms.txt).
SITE = boreale.Site("pulka", os.environ.get("SITE_URL"))
SITE_URL = SITE.url
VERSIONS = {}  # the projects' latest releases, for the menu of Boréale's sites (main())
# A pull request's preview: not for search engines (main's site is the one).
NOINDEX = os.environ.get("SITE_NOINDEX") == "1"
# The screenshots of tools/site_screenshots.py: <folder>/<language>/, named by tools/site_shots.py.
SCREENSHOT_DIR = os.environ.get("SITE_SCREENSHOTS", "")
# The built simulator (CI's build-web/simulator), to say on its buttons how
# much it downloads; none for a local build.
SIMULATOR_DIR = os.environ.get("SITE_SIMULATOR", "")
# The documentation's "Try it in the simulator" links (main's simulator, as
# GitHub shows them): the site's own simulator on the site, in its language.
SIMULATOR_URL = "https://pulka.boreale.dev/simulator/"
# The console's languages (boreale-site's): the site is built in those
# site/i18n/ has a catalog for (main()).
LANGUAGES = list(boreale.LANGUAGES)
# The texts every one of Boréale's sites has (the menu of Boréale's sites,
# the language button), boreale-site's i18n/: not in site/i18n/.
COMMON_TEXTS = boreale.common_catalogs()
# The documentation, in the sidebar's order.
DOCS = [("getting-started", "guide"), ("servers", "guide"), ("homebrew-sources", "guide"), ("downloads", "guide"), ("home-assistant", "guide"), ("themes", "guide"),
        ("troubleshooting", "guide"),
        ("config", "reference")]
# The documentation's folder of a language (docs/<folder>/), when not its own code.
DOC_FOLDERS = {"fr-CA": "fr"}
# The pages' Content-Security-Policy (GitHub Pages sends no headers): only the
# site's own files, no inline script, nothing from elsewhere.
# connect-src: also Umami's, which counts the audience (boreale-site's UMAMI_GATEWAY).
CSP = ("default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:; media-src 'self'; "
       f"font-src 'self'; connect-src 'self' {boreale.UMAMI_GATEWAY}; object-src 'none'; base-uri 'none'; "
       "form-action 'none'")
# The home page's walk from the server to the console: its steps' screens, in order.
WAY = ["catalogue", "game_sheet", "downloads", "library"]
# What else it does, a line each, with the page of the documentation about it.
MORE = {"homebrew": "homebrew-sources", "sent": "servers", "wishes": "servers", "messages": "servers", "ha": "home-assistant", "apps": "getting-started", "look": "themes"}
FAQ = ["what", "own", "cfw", "switch2", "https", "maintenance", "line", "away", "consoles", "name"]
# Until the first release, where it stands: what works, what is under way
# and what comes next, as the README's warning says it.
ROADMAP = ["done", "now", "next"]

ROOT = "."
APP_TEXTS = {}


def flat(d, prefix=""):
    out = {}
    for k, v in d.items():
        if isinstance(v, dict):
            out.update(flat(v, f"{prefix}{k}/"))
        else:
            out[f"{prefix}{k}"] = v
    return out


def read_json(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f)


def app_text(lang, key):
    if lang not in APP_TEXTS:
        APP_TEXTS[lang] = flat(read_json("resources", "i18n", lang, "pulka.json"))
    value = APP_TEXTS[lang].get(key) or flat(read_json("resources", "i18n", "en-US", "pulka.json")).get(key)
    if value is None:
        raise SystemExit(f"site: no app text {key!r}")
    return value.rstrip(".…").rstrip()   # "Find on this network…" as a menu's name


class Texts:
    """The home page's texts in one language, English underneath: the site's
    own (site/i18n/) and boreale-site's common ones. A text lives in one
    place: a site's catalog that has a common key stops the build.
    t[key] is t(key), for boreale-site's header and footer."""

    def __init__(self, lang, version):
        self.lang, self.version = lang, version
        path = os.path.join(ROOT, "site", "i18n", f"{lang}.json")
        own = read_json("site", "i18n", f"{lang}.json") if os.path.exists(path) else {}
        twice = sorted(set(own) & set(COMMON_TEXTS.get(lang, {})))
        if twice:
            raise SystemExit(f"site: site/i18n/{lang}.json has {', '.join(twice)}, boreale-site's (i18n/)")
        self.english = {**read_json("site", "i18n", "en-US.json"), **COMMON_TEXTS["en-US"]}
        self.own = {**own, **COMMON_TEXTS.get(lang, {})}

    def __call__(self, key, escape=True):
        value = self.own.get(key, self.english.get(key))
        if value is None:
            raise SystemExit(f"site: no text {key!r} in site/i18n/en-US.json")
        value = value.replace("{{version}}", self.version)
        value = re.sub(r"\{\{app:([^}]+)\}\}", lambda m: app_text(self.lang, m.group(1)), value)
        return html.escape(value) if escape else value

    def __getitem__(self, key):
        return self(key)


# ---- The documentation's versions ----------------------------------------

class DocSet:
    """The documentation being built: main's (from the repository), or the
    latest release's (from the files of its tag, its own screenshots under
    assets/<tag>/), at `prefix`: docs/ (the site's, the latest release's
    where it has the page in the language, main's otherwise), docs/dev/,
    docs/<tag>/."""

    def __init__(self, root, pages, tag=None, prefix=None):
        self.root, self.pages, self.tag = root, pages, tag
        self.prefix = prefix or (f"docs/{tag}/" if tag else "docs/")

    def asset(self, path):
        return f"{self.tag}/{path}" if self.tag else path


DEV_DOCS = DocSet(".", [])
LATEST_TAG = None        # the latest release's tag, when git has it
DOCSET = DEV_DOCS        # the one being built
RELEASE_DOCS = None      # the latest release's, when git has its tag
RELEASE_FILES = {}       # the release's images: their path under assets/ -> their file
UNRELEASED = []          # [(section, [(scope, subject, pull request)])]: main since the release
CHANGED = set()          # main's pages that are not the release's: new, or their English changed
NEW_SECTIONS = {}        # page -> the places (in its sections' order) of main's sections the release had not


def git(*args):
    """git's output in the repository, or None (no git, no history: a tarball,
    a shallow clone)."""
    try:
        return subprocess.run(["git", "-C", ROOT, *args], capture_output=True, text=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return None


def latest_tag():
    """The latest release's tag reachable from here (v1.2.0), or None."""
    out = git("describe", "--tags", "--abbrev=0", "--match", "v[0-9]*", "HEAD")
    return out.strip() if out else None


def release_docs(tag, into):
    """The release's documentation, its Markdown and screenshots out of its
    tag into `into`: a DocSet of the pages it had, or None."""
    listing = git("ls-tree", "-r", "--name-only", tag, "docs", "images/screenshots")
    if not listing:
        return None
    root = os.path.realpath(into)
    for path in listing.splitlines():
        target = os.path.realpath(os.path.join(root, path))
        if not target.startswith(root + os.sep):   # nothing outside `into`
            continue
        try:
            data = subprocess.run(["git", "-C", ROOT, "show", f"{tag}:{path}"], capture_output=True, check=True).stdout
        except (OSError, subprocess.CalledProcessError):
            return None
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with open(target, "wb") as f:
            f.write(data)
    pages = [(p, s) for p, s in DOCS if os.path.exists(os.path.join(into, "docs", f"{p}.md"))]
    return DocSet(into, pages, tag) if pages else None


# A commit's subject: "feat(console): protect a forwarder with the PIN (#263)".
COMMIT = re.compile(r"^(\w+)(?:\(([^)]*)\))?!?: (.+?)(?: \(#(\d+)\))?$")


def unreleased(tag):
    """What main has since `tag`, as the next release's notes will say it
    (release-please-config.json's sections, its hidden types left out)."""
    out = git("log", "--first-parent", "--format=%s", f"{tag}..HEAD")
    if not out:
        return []
    config = read_json("release-please-config.json")
    sections = {s["type"]: s["section"] for s in config["changelog-sections"] if not s.get("hidden")}
    order = list(dict.fromkeys(sections.values()))
    grouped = {}
    for subject in out.splitlines():
        m = COMMIT.match(subject)
        if not m or m.group(1) not in sections or subject.startswith("chore(main): release"):
            continue
        grouped.setdefault(sections[m.group(1)], []).append((m.group(2) or "", m.group(3), m.group(4)))
    return [(s, grouped[s]) for s in order if s in grouped]


def english_headings(root, page_name):
    """The sections of docs/<page>.md under `root`, in order (their anchors)."""
    with open(os.path.join(root, "docs", f"{page_name}.md"), encoding="utf-8") as f:
        return [github_slug(m) for m in re.findall(r"^#{2,3} (.+?)\s*$", f.read(), re.M)]


def compare_release():
    """Which of main's pages are not the release's (new, or their English
    changed), and in those the release had, which sections are new."""
    for page_name, _ in DOCS:
        if page_name not in dict(RELEASE_DOCS.pages):
            CHANGED.add(page_name)
            continue
        with open(os.path.join(DEV_DOCS.root, "docs", f"{page_name}.md"), encoding="utf-8") as f, \
                open(os.path.join(RELEASE_DOCS.root, "docs", f"{page_name}.md"), encoding="utf-8") as g:
            if f.read().rstrip() == g.read().rstrip():
                continue
        CHANGED.add(page_name)
        had = set(english_headings(RELEASE_DOCS.root, page_name))
        NEW_SECTIONS[page_name] = {i for i, h in enumerate(english_headings(DEV_DOCS.root, page_name)) if h not in had}


def release_serves(page_name, lang):
    """Whether the site's page (docs/<page>/) in `lang` is the latest
    release's: it had the page, written in that language."""
    if not RELEASE_DOCS or page_name not in dict(RELEASE_DOCS.pages):
        return False
    return lang == "en-US" or os.path.exists(os.path.join(RELEASE_DOCS.root, "docs", doc_folder(lang), f"{page_name}.md"))


# ---- Markdown ------------------------------------------------------------

def github_slug(value, separator="-"):
    """The anchor GitHub gives a heading, so links written for GitHub still work."""
    s = html.unescape(re.sub(r"<[^>]+>", "", value)).strip().lower()
    s = re.sub(r"[^\w\- ]", "", s)
    return s.replace(" ", separator)


ALERTS = {"NOTE": "note", "TIP": "tip", "IMPORTANT": "important", "WARNING": "warning", "CAUTION": "caution"}


def alerts(body):
    """GitHub's "> [!WARNING]" blockquotes as callouts."""
    def callout(m):
        kind = ALERTS[m.group(1)]
        return f'<div class="callout {kind}">\n<p>'
    body = re.sub(r"<blockquote>\s*<p>\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*(?:<br\s*/?>)?\s*", callout, body)
    # The blockquotes opened as callouts close as divs.
    out, stack = [], []
    for token in re.split(r"(<blockquote>|</blockquote>|<div class=\"callout [a-z]+\">)", body):
        if token == "<blockquote>" or token.startswith("<div class=\"callout"):
            stack.append(token)
            out.append(token)
        elif token == "</blockquote>":
            opened = stack.pop() if stack else "<blockquote>"
            out.append("</div>" if opened.startswith("<div") else token)
        else:
            out.append(token)
    return "".join(out)


def rewrite_links(body, source, lang, to_root, assets):
    """Links of a document of the repository (`source`, its path) as the site's."""
    folder = os.path.dirname(source)

    def target(url):
        parts = urlsplit(url)
        if url.startswith(SIMULATOR_URL) and not parts.fragment:
            # The tags a page was written with for GitHub (utm_source=github)
            # stay there: on the site, the link is to the site itself.
            kept = urlencode([(k, v) for k, v in parse_qsl(parts.query, keep_blank_values=True) if not k.startswith("utm_")])
            query = "&".join(q for q in [kept, f"lang={lang}"] if q)
            return f"{to_root}simulator/?{query}"
        if parts.scheme or url.startswith(("#", "mailto:")):
            return url
        path = os.path.normpath(os.path.join(folder, parts.path)).replace(os.sep, "/")
        anchor = f"#{parts.fragment}" if parts.fragment else ""
        name = os.path.basename(path)
        if path.startswith("docs/") and name.endswith(".md") and name[:-3] in dict(DOCSET.pages):
            # From main's page on docs/, to a page docs/ shows as the
            # release's: main's, at docs/dev/ (its sections, its anchors).
            prefix = DOCSET.prefix
            if prefix == "docs/" and not DOCSET.tag and release_serves(name[:-3], lang):
                prefix = "docs/dev/"
            return f"{to_root}{lang_dir(lang)}{prefix}{name[:-3]}/{anchor}"
        if path == "README.md":
            return f"{to_root}{lang_dir(lang)}{anchor}"
        # The console's in the page's language: main's only (a release keeps its own).
        if not DOCSET.tag and path.startswith("images/screenshots/") and name[:-4] in site_shots.SCREENS:
            path = screenshot(lang, name[:-4])
        if path.startswith("images/"):
            asset = DOCSET.asset(path)
            if DOCSET.tag:
                RELEASE_FILES[asset] = os.path.join(DOCSET.root, path)
            assets.add(asset)
            return f"{to_root}assets/{asset}"
        return f"{REPO_URL}/blob/{DOCSET.tag or 'main'}/{path}{anchor}"

    body = re.sub(r'(href|src)="([^"]+)"', lambda m: f'{m.group(1)}="{html.escape(target(html.unescape(m.group(2))))}"', body)
    return body


def screenshot(lang, name, theme="light", phone=False):
    """The screenshot `name` under assets/: the console's in `lang` and
    `theme` when SITE_SCREENSHOTS has it, else the English one of
    images/screenshots/, whole and in the light theme."""
    file = site_shots.file(name, theme, phone)
    if SCREENSHOT_DIR and os.path.exists(os.path.join(SCREENSHOT_DIR, lang, file)):
        return f"images/screenshots/{lang}/{file}"
    return f"images/screenshots/{name}.png"


def shot(t, lang, to_root, name, assets, **options):
    """A screen of the console in the page, in the visitor's theme, a phone's
    own cut of it, the way to it in the simulator and, for the ones filmed, the
    clip of it in use (tools/site_shots.py). landscape.shot()'s options."""
    def address(theme, phone=False):
        path = screenshot(lang, name, theme, phone)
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


def themed(body, lang, to_root, assets):
    """The documentation's screenshots of the console, each in the visitor's theme."""
    def picture(m):
        light = m.group(1)
        dark = light.replace("-light.webp", "-dark.webp")
        assets.add(dark)
        return (f'<picture><source media="(prefers-color-scheme: dark)" srcset="{to_root}assets/{dark}">{m.group(0)}</picture>')
    return re.sub(rf'<img [^>]*src="{re.escape(to_root)}assets/(images/screenshots/{re.escape(lang)}/[\w-]+-light\.webp)"[^>]*>', picture, body)


def back_to_readme(text):
    """Without the docs' "Back to the README." (GitHub's way back, not the
    site's): the sentence that ends with the link to the README, in any language."""
    return re.sub(r"[ \u3000]?[^.!?。！？\n]*\[README\]\([^)]*\)[.。]?", "", text, count=1)


TRANSLATED = re.compile(r"<!-- translated from (docs/[\w-]+\.md), sha256 ([0-9a-f]{12}) -->")


def english_hash(source):
    with open(os.path.join(DOCSET.root, source), "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()[:12]


def plain(html_text):
    """The text of some HTML, on one line."""
    return re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", "", html_text))).strip()


def doc_folder(lang):
    """docs/<folder>/: the documentation in `lang`, where it has the page."""
    return DOC_FOLDERS.get(lang, lang)


def doc_source(page, lang):
    """The Markdown `lang` reads for docs/<page>.md, and whether it is in that language."""
    folder = doc_folder(lang)
    if lang != "en-US" and os.path.exists(os.path.join(DOCSET.root, "docs", folder, f"{page}.md")):
        return f"docs/{folder}/{page}.md", True
    return f"docs/{page}.md", lang == "en-US"


def outdated(source):
    """Whether a translation's English page changed since it was translated."""
    with open(os.path.join(DOCSET.root, source), encoding="utf-8") as f:
        mark = TRANSLATED.search(f.readline())
    return bool(mark) and english_hash(mark.group(1)) != mark.group(2)


def render_doc(page, lang, to_root, assets):
    """(title, html, toc, translated, source path) of docs/<page>.md for `lang`."""
    source, translated = doc_source(page, lang)
    with open(os.path.join(DOCSET.root, source), encoding="utf-8") as f:
        text = back_to_readme(f.read())
    md = markdown.Markdown(extensions=["tables", "fenced_code", "sane_lists", "toc"],
                           extension_configs={"toc": {"slugify": github_slug, "toc_depth": "2-3"}})
    body = md.convert(text)
    title_match = re.search(r"<h1[^>]*>(.*?)</h1>", body, re.S)
    title = re.sub(r"<[^>]+>", "", title_match.group(1)) if title_match else page
    body = re.sub(r"<h1[^>]*>.*?</h1>", "", body, count=1, flags=re.S)
    body = alerts(rewrite_links(body, source, lang, to_root, assets))
    # A paragraph for GitHub only (<!-- github-only --> before it): what the
    # site shows otherwise, such as screenshots in the page's language.
    body = re.sub(r"<!-- github-only[^>]*-->\s*<p>.*?</p>\s*", "", body, flags=re.S)
    body = re.sub(r"<table>.*?</table>", screenshot_table, body, flags=re.S)
    body = themed(body, lang, to_root, assets)
    body = re.sub(r"<table>", '<div class="table"><table>', body).replace("</table>", "</table></div>")
    return html.unescape(title), body, md.toc_tokens, translated, source


def screenshot_table(m):
    """A table of screenshots under their names (a row of names, a row of
    images, and so on): a grid of figures, each image with its name, which a
    phone shows one under the other. Any other table as it is."""
    rows = [re.findall(r"<t[hd][^>]*>(.*?)</t[hd]>", row, re.S)
            for row in re.findall(r"<tr>(.*?)</tr>", m.group(0), re.S)]
    pairs = list(zip(rows[0::2], rows[1::2]))
    if len(rows) < 2 or len(rows) % 2 or not all(
            len(names) == len(images) and all(re.fullmatch(r"\s*<img [^>]*>\s*", c) for c in images)
            for names, images in pairs):
        return m.group(0)
    figures = "\n".join(f"<figure>{image.strip()}<figcaption>{name.strip()}</figcaption></figure>"
                       for names, images in pairs for name, image in zip(names, images))
    return f'<div class="shots">\n{figures}\n</div>'


# ---- Pages ------------------------------------------------------------

def json_ld(data):
    """Structured data for search engines and AI assistants (schema.org): a
    data block, not a script, so the Content-Security-Policy lets it be."""
    text = json.dumps(data, ensure_ascii=False, indent=1).replace("</", "<\\/")
    return f'  <script type="application/ld+json">\n{text}\n  </script>\n'


def home_title(t):
    """The home page's title in the browser's tab, a search and a shared link: Pulka's tagline, which the
    share image says too (boreale-site's tools/share_images.py). The page itself opens on `hero_title`."""
    return f"Pulka — {t('tagline', escape=False)}"


def page(t, lang, to_root, path, title, body, description=None, body_class="", full_title=None, structured=(),
         markdown_url=None, indexed=True, hero="", lost=""):
    """A whole page: `path` is its place under the language's folder ('' or 'docs/x/').
    The header and the `hero` stand on the sky, over the place Pulka's home
    page opens on or, on any other page, over a quieter one."""
    code, folder, _, html_lang = next(l for l in LANGUAGES if l[0] == lang)
    description = description or t("meta_description")
    head = []
    if indexed:
        url = f"{SITE_URL}{lang_dir(lang)}{path}"
        head.append(f'  <link rel="canonical" href="{url}">')
        head += [f'  <link rel="alternate" hreflang="{hl}" href="{SITE_URL}{f"{d}/" if d else ""}{path}">'
                 for _, d, _, hl in LANGUAGES]
        head.append(f'  <link rel="alternate" hreflang="x-default" href="{SITE_URL}{path}">')
        head.append(f'  <meta property="og:url" content="{url}">')
    if markdown_url:
        head.append(f'  <link rel="alternate" type="text/markdown" href="{markdown_url}">')
    if NOINDEX or not indexed:
        head.append('  <meta name="robots" content="noindex">')
    home = f"{to_root}{lang_dir(lang)}"
    opens = "home" in body_class.split()   # on the scene
    full_title = full_title or ("Pulka" if not title else f"{title} · Pulka")
    head_extra = "\n".join(head)
    nav_links = [("nav_features", f"{home}#features"), ("nav_servers", f"{home}#servers"),
                 ("nav_install" if changelog_releases() else "nav_status", f"{home}#install"),
                 ("nav_docs", f"{home}docs/getting-started/", {"aria-current": "page"} if path.startswith("docs/") else {})]
    footer = landscape.footer(
        SITE, lang, t, to_root,
        columns=[(t("docs_title"), [(t(f"doc_{p}"), f"{home}docs/{p}/") for p, s in DOCS if s == "guide"]),
                 ("Pulka", [("GitHub", REPO_URL), (t("footer_changelog"), f"{home}changelog/"),
                                (t("releases_feed"), f"{SITE_URL}releases.atom"),
                                (t("report_bug_soon"), None)])],
        about=[t("footer_license")], fine=t("footer_nintendo"))
    # The audience, counted by Umami Cloud (site/README.md), only from the
    # site's own address; a pull request's preview has none.
    umami = "" if NOINDEX else f"  {SITE.audience(to_root)}\n"
    # The English home page, where boreale-site's lang.js sends a first visit
    # on to the browser's language.
    # The root's 404.html (`lost`, the site's path) sends to its language's.
    first_visit = " data-first-visit" if lang == "en-US" and opens else f' data-lost="{lost}"' if lost else ""
    return f"""<!doctype html>
<html lang="{html_lang}" data-lang="{code}"{first_visit}>
<head>
  <meta charset="utf-8">
  <meta name="referrer" content="no-referrer">
  <meta http-equiv="Content-Security-Policy" content="{CSP}">
  <meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
  <title>{html.escape(full_title)}</title>
  <meta name="description" content="{description}">
{head_extra}
  <meta property="og:type" content="website">
  <meta property="og:site_name" content="Pulka">
  <meta property="og:locale" content="{OG_LOCALES[code]}">
  <meta property="og:title" content="{html.escape(full_title)}">
  <meta property="og:description" content="{description}">
{textwrap.indent(SITE.share_image(code, home_title(t)), "  ")}
{landscape.theme(to_root if opens else None)}
  <link rel="icon" href="{to_root}assets/favicon.svg" type="image/svg+xml">
  <link rel="apple-touch-icon" href="{to_root}assets/apple-touch-icon.png">
  <meta name="apple-mobile-web-app-title" content="Pulka">
  <meta name="format-detection" content="telephone=no">
  <meta name="application-name" content="Pulka">
  <link rel="manifest" href="{to_root}assets/site.webmanifest">
  <link rel="sitemap" type="application/xml" href="{SITE_URL}sitemap.xml">
  <link rel="alternate" type="application/atom+xml" title="Pulka releases" href="{SITE_URL}releases.atom">
{"".join(json_ld(d) for d in structured)}
  <script src="{to_root}assets/moved.js"></script>
  <script src="{to_root}assets/lang.js"></script>
  <link rel="preload" href="{to_root}assets/fonts/sora.woff2" as="font" type="font/woff2" crossorigin>
  <link rel="preload" href="{to_root}assets/fonts/figtree.woff2" as="font" type="font/woff2" crossorigin>
  <link rel="stylesheet" href="{to_root}assets/boreale.css">
  <link rel="stylesheet" href="{to_root}assets/landscape.css">
  <link rel="stylesheet" href="{to_root}assets/site.css">
  <script src="{to_root}assets/chrome.js" defer></script>
{umami}</head>
<body class="{body_class}">
  {SITE.skip(t)}
  {landscape.sky() if opens else SITE.sky()}
  {landscape.header(SITE, lang, t, to_root, path, links=nav_links, cta=("nav_simulator", f"{to_root}simulator/?lang={code}"),
                    github=REPO_URL, label="Pulka", latest=VERSIONS, home=home)}
{hero}  </div>
  <main id="main">
{body}
  </main>
  {footer}
  <dialog class="lightbox" aria-label="{t('screens')}">
    <figure><img alt=""><figcaption></figcaption></figure>
    <button type="button" class="lightbox-close" aria-label="{t('close')}"></button>
    <button type="button" class="lightbox-prev" aria-label="{t('previous')}"></button>
    <button type="button" class="lightbox-next" aria-label="{t('next')}"></button>
  </dialog>
  <script src="{to_root}assets/boreale.js"></script>
  <script src="{to_root}assets/site.js"></script>
</body>
</html>
"""


def try_button(t, lang, to_root):
    """The simulator, and what it downloads (site.js writes the size)."""
    weight = simulator_size()
    size = f' <span class="size" data-bytes="{weight}"></span>' if weight else ""
    return f'<a class="button primary" href="{to_root}simulator/?lang={lang}">{t("try")}{size}</a>'


def home_hero(t, lang, to_root):
    """The home page's opening, and the place it stands over (tools/site_scene.py)."""
    return f"""    <section class="hero">
      <h1>{t('hero_title')}</h1>
      <p class="lede">{t('hero_text')}</p>
      <p class="actions">{try_button(t, lang, to_root)}
        <a class="button" href="#features">{t('hero_more')}</a>
        <small>{t('hero_simulator') if changelog_releases() else t('hero_soon')}</small></p>
    </section>
    {landscape.scene(site_scene.PLACE, t('scene_label', escape=False), ground=site_scene.GROUND)}
"""


def home_install(t, home):
    """How to install the latest release; until there is one, where Pulka
    stands and how to follow it."""
    releases = changelog_releases()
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
            <a class="button feed" href="{SITE_URL}releases.atom">{t('releases_feed')}</a></p></div>
      </div>
      <ol class="road">
{road}
      </ol>
    </section>
"""


def home_body(t, lang, to_root, assets):
    """The home page under its opening: what to know first, the way of a game
    from the server to the console, what it does for you (a download that goes
    on, several servers, one's saves, an idea for tonight, the sign-in), what it works with,
    where it stands, the questions, and the way in again."""
    home = f"{to_root}{lang_dir(lang)}"
    picture = lambda name, **options: shot(t, lang, to_root, name, assets, **options)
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
      <ol class="way">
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

{home_install(t, home)}
    <section id="faq" class="section split">
      <h2>{t('faq_title')}</h2>
      <div class="questions">
{questions}
      </div>
    </section>

    <div class="ground">
      <section class="section">
        <div class="section-head"><h2>{t('close_title')}</h2><p>{t('close_text')}</p></div>
        <p class="actions">{try_button(t, lang, to_root)}
          <a class="button" href="{home}docs/getting-started/">{t('close_docs')}</a></p>
      </section>
    </div>
"""


def inner_hero(title):
    """The opening of any page but the home page: its title, on the sky."""
    return f'''    <section class="hero hero-inner">
      <h1>{html.escape(title)}</h1>
    </section>
'''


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


def docs_search(t, lang, to_root):
    """The documentation's search box: site.js shows it, and searches docs/search.json."""
    return (f'      <div class="doc-search" hidden><input type="search" data-audience="search" placeholder="{html.escape(app_text(lang, "library/search"))}"'
            f' aria-label="{t("search_placeholder")}" aria-controls="doc-results" autocomplete="off"'
            f' autocapitalize="off" autocorrect="off" spellcheck="false" enterkeyhint="search"'
            f' data-index="{to_root}{lang_dir(lang)}docs/search.json" data-none="{t("search_none")}">'
            f'<kbd class="search-key" aria-hidden="true">/</kbd>'
            f'<ol id="doc-results" class="doc-results" hidden></ol></div>')


def search_entries(page_name, title, body):
    """The search index' entries of a page: its introduction, then each section (h2)."""
    parts = re.split(r'<h2 id="([^"]*)">(.*?)</h2>', body, flags=re.S)
    entries = [{"p": title, "h": "", "u": f"docs/{page_name}/", "t": plain(parts[0])[:1500]}]
    for i in range(1, len(parts), 3):
        entries.append({"p": title, "h": plain(parts[i + 1]), "u": f"docs/{page_name}/#{parts[i]}",
                        "t": plain(parts[i + 2])[:3000]})
    return entries


def other_entries(t):
    """The search index' entries beside the documentation: the home page's
    questions (what a visitor types) and each release of the changelog,
    their addresses from the language's folder (site.js opens a question or
    an older release a link leads to)."""
    entries = [{"p": t("faq_title", escape=False), "h": t(f"faq_{q}_q", escape=False), "u": f"#faq-{q}",
                "t": t(f"faq_{q}_a", escape=False)} for q in FAQ]
    entries += [{"p": t("footer_changelog", escape=False), "h": version, "u": f"changelog/#v{version}",
                 "t": plain(body)[:3000]} for version, _, body in changelog_releases()]
    return entries


def docs_list(t, lang, to_root, current):
    home = f"{to_root}{lang_dir(lang)}"
    out = []
    for section in ("guide", "reference"):
        items = "".join(
            f'<li><a href="{home}{DOCSET.prefix}{p}/"{" aria-current=\"page\"" if p == current else ""}>{t(f"doc_{p}")}</a></li>'
            for p, s in DOCSET.pages if s == section)
        if not items:
            continue
        out.append(f'      <div class="doc-group"><h3>{t(f"docs_{section}")}</h3><ul>{items}</ul></div>')
    return f'      <div class="doc-list">\n' + "\n".join(out) + "\n      </div>"


def doc_versions(t, lang, to_root, page_name):
    """The documentation's two versions, the latest release's and main's, as
    links to this page in each (to the first page of the release's when it
    did not have this one): (the switch, the release's link, main's link)."""
    if not RELEASE_DOCS:
        return "", "", ""
    home = f"{to_root}{lang_dir(lang)}"
    released = [p for p, _ in RELEASE_DOCS.pages]
    release = f"{home}{RELEASE_DOCS.prefix}{page_name if page_name in released else released[0]}/"
    main_page = f"{home}docs/dev/{page_name}/"
    current = ' aria-current="page"'
    switch = (f'      <nav class="doc-versions" aria-label="{t("doc_version")}">'
              f'<a href="{release}"{current if DOCSET.tag else ""}>{RELEASE_DOCS.tag}</a>'
              f'<a href="{main_page}"{"" if DOCSET.tag else current}>{t("doc_dev")}</a></nav>')
    return switch, release, main_page


def release_text(t, key):
    """A text naming the latest release (its tag, v1.2.0)."""
    return t(key).replace("{{release}}", LATEST_TAG or "")


def section_anchor(page_name, lang, english_id):
    """The anchor in `lang`'s page of the section English calls `english_id`:
    the heading at the same place (a translation keeps the page's sections),
    else the page itself."""
    def headings(source):
        with open(os.path.join(DEV_DOCS.root, source), encoding="utf-8") as f:
            return [github_slug(m) for m in re.findall(r"^#{2,3} (.+?)\s*$", f.read(), re.M)]
    english = headings(f"docs/{page_name}.md")
    source, _ = doc_source(page_name, lang)
    own = headings(source)
    if english_id not in english or len(own) != len(english):
        return ""
    return f"#{own[english.index(english_id)]}"


def doc_body(t, lang, to_root, page_name, assets):
    title, body, toc, translated, source = render_doc(page_name, lang, to_root, assets)
    versions, release_page, main_page = doc_versions(t, lang, to_root, page_name)
    untranslated = release_text(t, "doc_release_untranslated") if DOCSET.tag else t("doc_untranslated")
    note = "" if translated else f'      <p class="callout note">{untranslated}</p>\n'
    if translated and lang != "en-US" and outdated(source):
        note = (f'      <p class="callout note">{t("doc_outdated")} '
                f'<a href="{to_root}{DOCSET.prefix}{page_name}/" hreflang="en">{t("doc_english")}</a></p>\n')
    # Which version this page describes, and the other one: main's says so
    # where it is not the release's (a new page, or one that changed).
    if DOCSET.tag:
        note = (f'      <p class="callout tip">{release_text(t, "doc_release_note")} '
                f'<a href="{main_page}">{t("doc_release_see_dev")}</a></p>\n') + note
    elif RELEASE_DOCS and page_name in CHANGED:
        new_page = page_name not in dict(RELEASE_DOCS.pages)
        links = [] if new_page else [f'<a href="{release_page}">{release_text(t, "doc_dev_see_release")}</a>']
        # What's coming: the changelog's section, there only when main has a
        # change its notes will list (not when it has only hidden ones: ci, chore).
        if UNRELEASED:
            links.append(f'<a href="{to_root}{lang_dir(lang)}changelog/#dev">{t("doc_dev_whats_new")}</a>')
        note = (f'      <p class="callout note">{release_text(t, "doc_dev_new_page" if new_page else "doc_dev_note")} '
                f'{" · ".join(links)}</p>\n') + note
    # The page's sections (its h2: toc_depth leaves the h1 out).
    toc_items = "".join(f'<li><a href="#{h["id"]}">{h["name"]}</a></li>' for h in toc)
    # The same under the page's first paragraph where there is no room for
    # them beside the page (a phone, a tablet): folded.
    shown = body
    if toc_items:
        folded = (f'<details class="toc-mobile"><summary>{t("on_this_page")}</summary>'
                  f'<ul>{toc_items}</ul></details>\n')
        # After the first paragraph when nothing but comments comes before it.
        start = body.find("<p>")
        end = 0
        if start >= 0 and not re.sub(r"<!--.*?-->", "", body[:start], flags=re.S).strip():
            end = body.find("</p>", start) + len("</p>")
            end += body[end:end + 1] == "\n"
        shown = body[:end] + folded + body[end:]
    # main's sections the release had not: "New", in any language (a
    # translation keeps the English page's sections, in the same order).
    new = set() if DOCSET.tag else NEW_SECTIONS.get(page_name, set())
    count = len(re.findall(r'<h[23] id="', shown))
    if new and count != len(english_headings(DEV_DOCS.root, page_name)):
        new = set()
    places = iter(range(count))
    badge = f' <span class="new-badge">{t("doc_new")}</span>'
    # A translation's sections answer to the English anchors too (data-en,
    # site.js): the app's links (app::doc_url) name the English ones.
    english = english_headings(DOCSET.root, page_name) if translated and lang != "en-US" else []
    if len(english) != count:
        english = []

    def heading(m):
        at = next(places)
        alias = f' data-en="{english[at]}"' if english and english[at] != m.group(2) else ""
        return (f'<{m.group(1)} id="{m.group(2)}"{alias}>{m.group(3)}{badge if at in new else ""}'
                f'<a class="anchor" href="#{m.group(2)}"'
                f' aria-label="{t("anchor_link")}"></a></{m.group(1)}>')
    # A link to each section, to share it.
    shown = re.sub(r'<(h[23]) id="([^"]+)">(.*?)</h[23]>', heading, shown, flags=re.S)
    # The pages before and after this one, in the sidebar's order.
    names = [p for p, _ in DOCSET.pages]
    at = names.index(page_name)
    home = f"{to_root}{lang_dir(lang)}"
    pager = "".join(
        f'<a class="{cls}" href="{home}{DOCSET.prefix}{names[i]}/"><span>{t(label)}</span>{t(f"doc_{names[i]}")}</a>'
        for cls, label, i in (("prev", "previous", at - 1), ("next", "next", at + 1)) if 0 <= i < len(names))
    # The page's description: its first paragraph (the one under the title).
    first = re.search(r"<p>(.*?)</p>", body, re.S)
    description = plain(first.group(1)) if first else ""
    if len(description) > 180:
        description = description[:177].rsplit(" ", 1)[0] + "…"
    return title, translated, description, body, f"""    <div class="doc">
      <nav class="doc-nav" aria-label="{t('docs_title')}">
{versions}
{docs_search(t, lang, to_root) if DOCSET.prefix == "docs/" else ""}
{docs_list(t, lang, to_root, page_name)}
      </nav>
      <article class="prose" data-copy="{t('copy')}" data-copied="{t('copied')}">
{note}{shown}
        <nav class="pager" aria-label="{t('docs_title')}">{pager}</nav>
        <p class="edit"><a href="{REPO_URL}/blob/{DOCSET.tag or 'main'}/{source}">{t('doc_on_github')}</a></p>
      </article>
      {f'<nav class="toc" aria-label="{html.escape(title)}"><ul>{toc_items}</ul></nav>' if toc_items else ''}
    </div>
"""


# ---- For search engines and AI assistants ------------------------------

def markdown_lang(page, lang):
    """The language of the Markdown `lang`'s page of docs/<page>.md is published in."""
    source, _ = doc_source(page, lang)
    folder = source.split("/")[1] if source.count("/") == 2 else ""
    return next((code for code, *_ in LANGUAGES if code == folder), "en-US")


def markdown_langs():
    """The languages the documentation is written in: its Markdown and llms.txt are theirs."""
    return ["en-US"] + [code for code, *_ in LANGUAGES
                        if code != "en-US" and doc_folder(code) == code and os.path.isdir(os.path.join(ROOT, "docs", code))]


def markdown_doc(page, lang, assets):
    """docs/<page>.md as published next to its page, for AI assistants: its
    links absolute, to the site's Markdown, images and pages, else to GitHub."""
    source, _ = doc_source(page, lang)
    with open(os.path.join(ROOT, source), encoding="utf-8") as f:
        text = back_to_readme(f.read())
    folder = os.path.dirname(source)

    def target(m):
        url = m.group(2)
        parts = urlsplit(url)
        if parts.scheme or url.startswith(("#", "mailto:")):
            return m.group(0)
        path = os.path.normpath(os.path.join(folder, parts.path)).replace(os.sep, "/")
        anchor = f"#{parts.fragment}" if parts.fragment else ""
        name = os.path.basename(path)
        if path.startswith("docs/") and name.endswith(".md") and name[:-3] in dict(DOCS):
            url = f"{SITE_URL}{lang_dir(lang)}docs/{name[:-3]}.md{anchor}"
        elif path == "README.md":
            url = f"{SITE_URL}{lang_dir(lang)}{anchor}"
        elif path.startswith("images/"):
            assets.add(path)
            url = f"{SITE_URL}assets/{path}"
        else:
            url = f"{REPO_URL}/blob/main/{path}{anchor}"
        return f"{m.group(1)}{url}{m.group(3)}"

    return re.sub(r"(\]\()([^)\s]+)(\))", target, text)


def software(t, lang, version, url):
    """Pulka as schema.org describes an application."""
    return {
        "@context": "https://schema.org",
        "@type": "SoftwareApplication",
        "name": "Pulka",
        "url": url,
        "description": t("meta_description", escape=False),
        "applicationCategory": "UtilitiesApplication",
        "applicationSubCategory": "Game library client",
        "operatingSystem": "Nintendo Switch (Atmosphère custom firmware)",
        "softwareVersion": version.lstrip("v"),
        "downloadUrl": f"{REPO_URL}/releases",
        "releaseNotes": f"{REPO_URL}/blob/main/CHANGELOG.md",
        "license": "https://www.gnu.org/licenses/gpl-3.0.html",
        "isAccessibleForFree": True,
        "offers": {"@type": "Offer", "price": "0", "priceCurrency": "USD"},
        "image": f"{SITE_URL}assets/social/{lang}.jpg",
        "screenshot": [f"{SITE_URL}assets/{screenshot(lang, s)}" for s in WAY],
        "featureList": [t(f"{key}_text", escape=False) for key in ("way_1", "way_2", "way_3", "way_4", "resume", "saves", "stands", "safe")],
        "inLanguage": [hl for _, _, _, hl in LANGUAGES],
        "author": {"@type": "Person", "name": "JigSawFr", "url": "https://github.com/JigSawFr"},
        "sameAs": [REPO_URL],
    }


def home_data(t, lang, version):
    url = f"{SITE_URL}{lang_dir(lang)}"
    html_lang = next(l[3] for l in LANGUAGES if l[0] == lang)
    return [
        {"@context": "https://schema.org", "@type": "WebSite", "name": "Pulka", "url": url,
         "inLanguage": html_lang},
        software(t, lang, version, url),
        {"@context": "https://schema.org", "@type": "FAQPage", "inLanguage": html_lang,
         "mainEntity": [{"@type": "Question", "name": t(f"faq_{q}_q", escape=False),
                         "acceptedAnswer": {"@type": "Answer", "text": t(f"faq_{q}_a", escape=False)}}
                        for q in FAQ]},
    ]


def doc_data(t, lang, page_name, title, description, translated):
    home = f"{SITE_URL}{lang_dir(lang)}"
    url = f"{home}docs/{page_name}/"
    content_lang = next(l[3] for l in LANGUAGES if l[0] == (lang if translated else "en-US"))
    return [
        {"@context": "https://schema.org", "@type": "TechArticle", "headline": title, "description": description,
         "url": url, "inLanguage": content_lang, "about": {"@type": "SoftwareApplication", "name": "Pulka"},
         "isPartOf": {"@type": "WebSite", "name": "Pulka", "url": home}},
        {"@context": "https://schema.org", "@type": "BreadcrumbList", "itemListElement": [
            {"@type": "ListItem", "position": 1, "name": "Pulka", "item": home},
            {"@type": "ListItem", "position": 2, "name": t("docs_title", escape=False), "item": f"{home}docs/getting-started/"},
            {"@type": "ListItem", "position": 3, "name": title, "item": url}]},
    ]


def llms_txt(t, version, descriptions, full_docs=None):
    """llms.txt (llmstxt.org): what Pulka is and where its documentation
    is, in Markdown, for AI assistants; with `full_docs`, llms-full.txt, every
    page of the documentation in it."""
    p = lambda key: t(key, escape=False)
    lines = [
        "# Pulka", "",
        f"> {p('meta_description')}", "",
        p("hero_text"), "",
        f"- {p('faq_own_a')}",
        f"- {p('faq_cfw_a')}",
        (f"- Latest release: {version} — {REPO_URL}/releases/latest (`pulka.zip`, to extract at the root of the SD card)."
         if changelog_releases() else f"- No release yet: {REPO_URL}/releases"),
        f"- Free software under the GNU GPL v3: {REPO_URL}",
        f"- Try it in a browser, against a simulated console and a demo library server: {SITE_URL}simulator/",
        (f"- The website in other languages: "
         + ", ".join(f"{SITE_URL}{lang_dir(code)}llms.txt" for code in markdown_langs() if code != "en-US"))
        if t.lang == "en-US" else f"- English: {SITE_URL}llms.txt",
        "",
        "## Documentation", "",
    ]
    lines += [f"- [{p(f'doc_{name}')}]({SITE_URL}{lang_dir(t.lang)}docs/{name}.md): {descriptions[name]}"
              for name, _ in DOCS]
    lines += ["", f"## {p('faq_title')}", ""]
    for q in FAQ:
        lines += [f"### {p(f'faq_{q}_q')}", "", p(f"faq_{q}_a"), ""]
    lines += ["## Optional", "",
              f"- [Changelog]({SITE_URL}changelog/): every release's changes (Atom feed: {SITE_URL}releases.atom)",
              f"- [Contributing]({REPO_URL}/blob/main/CONTRIBUTING.md)"]
    if not full_docs:
        lines += [f"- [Every page of the documentation in one file]({SITE_URL}{lang_dir(t.lang)}llms-full.txt)"]
        return "\n".join(lines) + "\n"
    return "\n".join(lines) + "\n\n" + "\n\n".join(full_docs) + "\n"


# ---- The changelog --------------------------------------------------------

# A release's heading in CHANGELOG.md (release-please's): "## [1.2.0](compare link) (2026-10-18)" or "## 1.0.0 (2026-10-12)".
RELEASE = re.compile(r"^## \[?(\d+\.\d+\.\d+)\]?(?:\([^)]*\))? \((\d{4}-\d\d-\d\d)\)\s*$", re.M)


def changelog_releases():
    """[(version, date, html)] of CHANGELOG.md, the newest first."""
    with open(os.path.join(ROOT, "CHANGELOG.md"), encoding="utf-8") as f:
        text = f.read()
    heads = list(RELEASE.finditer(text))
    releases = []
    for i, m in enumerate(heads):
        end = heads[i + 1].start() if i + 1 < len(heads) else len(text)
        # Its sections one level up: h3 under the release's h2.
        body = markdown.markdown(text[m.end():end].replace("\n### ", "\n#### ").strip(), extensions=["sane_lists"])
        releases.append((m.group(1), m.group(2), body))
    return releases


def unreleased_body(t, lang):
    """What main has that no release has yet, as its notes will say it, and
    how to try it now: a development build."""
    if not UNRELEASED:
        return ""
    sections = []
    for section, entries in UNRELEASED:
        items = "".join(
            f'<li>{f"<strong>{html.escape(scope)}:</strong> " if scope else ""}{html.escape(subject)}'
            f'{f" (<a href=\"{REPO_URL}/pull/{pr}\">#{pr}</a>)" if pr else ""}</li>'
            for scope, subject, pr in entries)
        sections.append(f"      <h3>{html.escape(section)}</h3>\n      <ul>{items}</ul>")
    # main's page: the release's may not have the section yet.
    folder = "dev/" if release_serves("troubleshooting", lang) else ""
    try_it = f'../docs/{folder}troubleshooting/{section_anchor("troubleshooting", lang, "installing-another-build")}'
    return (f'      <h2 id="dev">{t("changelog_dev")}</h2>\n'
            f'      <p>{release_text(t, "changelog_dev_intro")} <a href="{try_it}">{t("changelog_dev_try")}</a></p>\n'
            + "\n".join(sections) + "\n")


def changelog_body(t, lang):
    """The changelog page: what main has since the latest release, then each
    release, its date, its notes (in English) and its download."""
    note = "" if lang == "en-US" else f'      <p class="callout note">{t("changelog_english")}</p>\n'
    parts = [unreleased_body(t, lang)] if UNRELEASED else []
    if not changelog_releases():
        parts.append(f'      <p>{t("soon_text")}</p>\n      <p class="actions"><a class="button" href="{REPO_URL}">{t("follow_cta")}</a></p>')
    for i, (version, date, body) in enumerate(changelog_releases()):
        notes = (f'{body.replace("<h4>", "<h3>").replace("</h4>", "</h3>")}\n'
                 f'      <p><a href="{REPO_URL}/releases/tag/v{version}">GitHub · v{version}</a></p>')
        when = f'<small><time datetime="{date}">{date}</time></small>'
        if i == 0:
            parts.append(f'      <div class="release-latest" data-version="{version}">'
                         f'<h2 id="v{version}">{version} {when}</h2>\n{notes}</div>')
            continue
        # The older ones folded, each open from a link to it (site.js).
        if i == 1:
            parts.append(f'      <h2 id="older">{t("changelog_older")}</h2>')
        parts.append(f'      <details class="release" id="v{version}" data-version="{version}"><summary>{version} {when}</summary>\n{notes}\n      </details>')
    # What changed since the version a console has (site.js): the releases
    # after it, the others hidden.
    since = (f'      <div class="since" hidden data-many="{t("since_many")}" data-latest="{t("since_latest")}"'
             f' data-unknown="{t("since_unknown")}">\n'
             f'        <label for="since-version">{t("since_label")}</label>\n'
             f'        <input id="since-version" type="text" inputmode="decimal" autocomplete="off" autocorrect="off"'
             f' spellcheck="false" enterkeyhint="done" placeholder="1.0.0">\n'
             f'        <p class="since-result" aria-live="polite"></p>\n      </div>\n')
    return f"""    <section class="section narrow page">
      <article class="prose">
{note}{since if changelog_releases() else ""}{chr(10).join(parts)}
        <p class="edit"><a href="{SITE_URL}releases.atom">Atom</a> · <a href="{REPO_URL}/blob/main/CHANGELOG.md">CHANGELOG.md</a></p>
      </article>
    </section>
"""


def releases_atom():
    """An Atom feed of the releases: a reader, or an assistant, follows Pulka's new versions."""
    releases = changelog_releases()
    entries = "".join(
        f"""  <entry>
    <title>Pulka {version}</title>
    <id>{REPO_URL}/releases/tag/v{version}</id>
    <link rel="alternate" type="text/html" href="{SITE_URL}changelog/#v{version}"/>
    <updated>{date}T00:00:00Z</updated>
    <content type="html">{html.escape(body)}</content>
  </entry>
""" for version, date, body in releases)
    updated = releases[0][1] if releases else "2026-01-01"
    return f"""<?xml version="1.0" encoding="utf-8"?>
<feed xmlns="http://www.w3.org/2005/Atom">
  <title>Pulka releases</title>
  <subtitle>Your game library, on a Nintendo Switch with Atmosphère</subtitle>
  <id>{SITE_URL}releases.atom</id>
  <link rel="self" href="{SITE_URL}releases.atom"/>
  <link rel="alternate" type="text/html" href="{SITE_URL}changelog/"/>
  <updated>{updated}T00:00:00Z</updated>
  <author><name>JigSawFr</name><uri>{REPO_URL}</uri></author>
  <icon>{SITE_URL}assets/icon.svg</icon>
{entries}</feed>
"""


def sitemap(paths):
    """Every page in every language, each with its other languages."""
    entries = []
    for path in paths:
        alternates = "".join(
            f'\n    <xhtml:link rel="alternate" hreflang="{hl}" href="{SITE_URL}{f"{d}/" if d else ""}{path}"/>'
            for _, d, _, hl in LANGUAGES)
        alternates += f'\n    <xhtml:link rel="alternate" hreflang="x-default" href="{SITE_URL}{path}"/>'
        for _, d, _, _ in LANGUAGES:
            entries.append(f'  <url>\n    <loc>{SITE_URL}{f"{d}/" if d else ""}{path}</loc>{alternates}\n  </url>')
    return ('<?xml version="1.0" encoding="UTF-8"?>\n'
            '<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9" xmlns:xhtml="http://www.w3.org/1999/xhtml">\n'
            + "\n".join(entries) + "\n</urlset>\n")


def redirect_page(to, canonical, html_lang):
    """A page that sends its visitor on at once (GitHub Pages has no
    redirects of its own): no script, which the CSP refuses inline."""
    return (f'<!doctype html>\n<html lang="{html_lang}">\n<meta charset="utf-8">\n<meta name="referrer" content="no-referrer">\n'
            f'<meta name="robots" content="noindex">\n<meta http-equiv="refresh" content="0; url={to}">\n'
            f'<link rel="canonical" href="{canonical}">\n<title>Pulka</title>\n<a href="{to}">{canonical}</a>\n')


def write(out, rel, text):
    path = os.path.join(out, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if rel.endswith(".html"):
        text = SITE.links_out(text)
    elif rel.endswith((".md", ".txt")):
        text = SITE.untagged(text)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


def main():
    global ROOT
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    out = sys.argv[1]
    ROOT = sys.argv[2] if len(sys.argv) > 2 else "."
    # The languages site/i18n/ has a catalog for, English first.
    global LANGUAGES
    LANGUAGES = [l for l in LANGUAGES if os.path.exists(os.path.join(ROOT, "site", "i18n", f"{l[0]}.json"))]
    version = "v" + read_json(".release-please-manifest.json")["."]
    # Pulka's own once it has a release (its menu line says "Coming soon" until then).
    global VERSIONS
    VERSIONS = {**boreale.latest_versions(), **({"pulka": version[1:]} if changelog_releases() else {})}
    # The documentation in two versions: main's, and the latest release's
    # out of its tag, with what main has since (git's history: none in a
    # tarball or a shallow clone, and the site has main's alone).
    global DOCSET, DEV_DOCS, RELEASE_DOCS, LATEST_TAG, UNRELEASED
    DEV_DOCS = DOCSET = DocSet(ROOT, list(DOCS))
    LATEST_TAG = latest_tag()
    release_dir = tempfile.mkdtemp(prefix="pulka-release-")
    if LATEST_TAG:
        RELEASE_DOCS = release_docs(LATEST_TAG, release_dir)
        UNRELEASED = unreleased(LATEST_TAG)
    if RELEASE_DOCS:
        compare_release()
    os.makedirs(out, exist_ok=True)
    assets = set()
    pages = 0
    md_langs = markdown_langs()
    for lang, folder, _, html_lang in LANGUAGES:
        t = Texts(lang, version)
        base = f"{folder}/" if folder else ""
        to_root = "../" if folder else ""
        write(out, f"{base}index.html", page(t, lang, to_root, "", "", home_body(t, lang, to_root, assets), body_class="home",
                                             hero=home_hero(t, lang, to_root),
                                             full_title=home_title(t),
                                             structured=home_data(t, lang, version)))
        descriptions, markdown, index = {}, [], []
        for name, _ in DOCS:
            doc_root = to_root + "../../"
            # The site's page: the latest release's where it has it in this
            # language (what a console runs), else main's.
            source = RELEASE_DOCS if release_serves(name, lang) else DEV_DOCS
            DOCSET = DocSet(source.root, list(DOCS), source.tag, "docs/")
            title, translated, description, content, body = doc_body(t, lang, doc_root, name, assets)
            DOCSET = DEV_DOCS
            index += search_entries(name, t(f"doc_{name}", escape=False), content)
            descriptions[name] = description
            md_lang = markdown_lang(name, lang)
            # A page not translated yet is named in the reader's language (its sidebar's name).
            shown = title if translated else t(f"doc_{name}", escape=False)
            write(out, f"{base}docs/{name}/index.html",
                  page(t, lang, doc_root, f"docs/{name}/", shown, body, description=html.escape(description), hero=inner_hero(shown),
                       structured=doc_data(t, lang, name, shown, description, translated),
                       markdown_url=f"{SITE_URL}{lang_dir(md_lang)}docs/{name}.md"))
            # The Markdown of each page, in the languages it is written in.
            if lang in md_langs:
                text = markdown_doc(name, lang, assets)
                write(out, f"{base}docs/{name}.md", text)
                markdown.append(text)
            pages += 1
        # docs/ itself (an address typed or cut short by hand): the guide's
        # first page, not the page not found.
        first = DOCS[0][0]
        write(out, f"{base}docs/index.html", redirect_page(f"{first}/", f"{SITE_URL}{base}docs/{first}/", html_lang))
        index += other_entries(t)
        write(out, f"{base}docs/search.json", json.dumps(index, ensure_ascii=False, separators=(",", ":")))
        write(out, f"{base}changelog/index.html",
              page(t, lang, to_root + "../", "changelog/", t("footer_changelog", escape=False), changelog_body(t, lang),
                   hero=inner_hero(t("footer_changelog", escape=False))))
        pages += 1
        # Each version at its own address, the one docs/ does not show beside
        # it: main's (docs/dev/) and the latest release's (docs/<tag>/, its
        # pages in its own languages, English otherwise, said so). Not
        # indexed: docs/ is the site's.
        if RELEASE_DOCS:
            for docset, label in ((DocSet(DEV_DOCS.root, list(DOCS), None, "docs/dev/"), t("doc_dev", escape=False)),
                                  (RELEASE_DOCS, RELEASE_DOCS.tag)):
                DOCSET = docset
                for name, _ in docset.pages:
                    title, translated, description, _, body = doc_body(t, lang, to_root + "../../../", name, assets)
                    shown = title if translated else t(f"doc_{name}", escape=False)
                    write(out, f"{base}{docset.prefix}{name}/index.html",
                          page(t, lang, to_root + "../../../", f"{docset.prefix}{name}/", f"{shown} · {label}",
                               body, hero=inner_hero(shown), description=html.escape(description), indexed=False))
                    pages += 1
            DOCSET = DEV_DOCS
        if lang in md_langs:
            write(out, f"{base}llms.txt", llms_txt(t, version, descriptions))
            write(out, f"{base}llms-full.txt", llms_txt(t, version, descriptions, markdown))
        pages += 1
    write(out, "sitemap.xml", sitemap([""] + [f"docs/{name}/" for name, _ in DOCS] + ["changelog/"]))
    write(out, "releases.atom", releases_atom())
    # robots.txt counts only at a domain's root: on a custom domain (not
    # <owner>.github.io/<repo>/, nor a preview's folder). Every crawler,
    # search engines' and AI assistants' alike, is welcome.
    if urlsplit(SITE_URL).path == "/":
        write(out, "robots.txt", f"User-agent: *\nAllow: /\n\nSitemap: {SITE_URL}sitemap.xml\n")
    # GitHub Pages serves the root's 404.html, the English one, at any path:
    # its links start from the site's root (SITE_BASE, the site's address'
    # path by default), and boreale-site's lang.js
    # sends the visitor to the 404.html of the address' language (/fr/…),
    # else of the one chosen, else of the browser's. Under the sky, as the
    # home page's hero.
    base_url = os.environ.get("SITE_BASE") or urlsplit(SITE_URL).path
    for lang, folder, _, _ in LANGUAGES:
        t = Texts(lang, version)
        base = f"{folder}/" if folder else ""
        write(out, f"{base}404.html", page(t, lang, base_url, "", t("not_found_title"), "",
              hero=f"""    <section class="hero hero-inner lost">
      <h1>{t("not_found_title")}</h1><p class="lede">{t("not_found_text")}</p>
      <p class="actions"><a class="button primary" href="{base_url}{base}">{t("home")}</a></p>
    </section>
""", body_class="not-found-page", indexed=False, lost=base_url if not folder else ""))
    # The site's own files, then what the pages use from the repository and
    # the screenshots of tools/site_screenshots.py.
    # Afresh: boreale-site's assets would be found twice in a site built before.
    shutil.rmtree(os.path.join(out, "assets"), ignore_errors=True)
    shutil.copytree(os.path.join(ROOT, "site", "assets"), os.path.join(out, "assets"), dirs_exist_ok=True)
    # boreale-site's: the fonts, the marks, Umami's tracker, lang.js, boreale.css and boreale.js.
    boreale.copy_assets(Path(out))
    shutil.copy(os.path.join(ROOT, "branding", "icon.svg"), os.path.join(out, "assets", "icon.svg"))
    # The tab's: the mark, which still reads at 16 px (Boréale's brand kit).
    shutil.copy(os.path.join(ROOT, "branding", "mark.svg"), os.path.join(out, "assets", "favicon.svg"))
    # An iPhone's home screen takes a PNG, not the SVG (Boréale's brand kit).
    touch = os.path.join(ROOT, "images", "apple-touch-icon.png")
    shutil.copy(touch, os.path.join(out, "assets", "apple-touch-icon.png"))
    # Added to a phone's home screen: "Pulka", not the page's whole title
    # (Android reads the manifest, iOS apple-mobile-web-app-title). The site
    # opens in the browser, at its root (the visitor's language from there).
    write(out, "assets/site.webmanifest", json.dumps({
        "name": "Pulka", "short_name": "Pulka", "start_url": "../", "scope": "../", "display": "browser",
        "background_color": "#0b1424", "theme_color": "#0b1424",
        "icons": [{"src": "icon.svg", "sizes": "any", "type": "image/svg+xml"},
                  {"src": "icon-192.png", "sizes": "192x192", "type": "image/png"},
                  {"src": "icon-512.png", "sizes": "512x512", "type": "image/png"},
                  {"src": "icon-512.png", "sizes": "512x512", "type": "image/png", "purpose": "maskable"}],
        # A long press on the icon (Android): the simulator, in the phone's
        # language (one manifest for every language: a page of the
        # documentation would be the English one).
        "shortcuts": [{"name": "Simulator", "url": "../simulator/",
                       "icons": [{"src": "icon-192.png", "sizes": "192x192", "type": "image/png"}]}]}, indent=1) + "\n")
    for name in ("icon-192.png", "icon-512.png"):
        shutil.copy(os.path.join(ROOT, "images", name), os.path.join(out, "assets", name))
    # At a domain's root (as robots.txt), what browsers, bookmarks, iOS and
    # link previews ask for there without reading the page.
    if urlsplit(SITE_URL).path == "/":
        shutil.copy(touch, os.path.join(out, "apple-touch-icon.png"))
        shutil.copy(os.path.join(ROOT, "images", "favicon.ico"), os.path.join(out, "favicon.ico"))
    for path in sorted(assets):
        os.makedirs(os.path.dirname(os.path.join(out, "assets", path)), exist_ok=True)
        if path in RELEASE_FILES:
            source = RELEASE_FILES[path]
        elif path.startswith("images/screenshots/") and path.count("/") == 3:
            source = os.path.join(SCREENSHOT_DIR, *path.split("/")[2:])
        else:
            source = os.path.join(ROOT, path)
        shutil.copy(source, os.path.join(out, "assets", path))
    shutil.rmtree(release_dir, ignore_errors=True)
    open(os.path.join(out, ".nojekyll"), "w").close()
    print(f"site: {pages} pages in {len(LANGUAGES)} languages, {len(assets)} images, in {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Static checks on the app resources (run in CI and by `make check`).

The checks every app shares are the kit's (library/boreale-kit/tools/
app_resources.py, which lists them); here are Pulka's own:

- no language keeps a text in English: a value identical to en-US is an error
  unless tools/same_as_english.json lists it for that language (a name, or a
  word the language shares with English), and that list has no stale entry;
- no catalog hides one of Aurore's by taking its name;
- a theme colour or image slot (THEME_KEYS: "pulka/dial/...",
  "pulka/cover/...") is listed by docs/themes.md;
- web/app.js's configSchema is config::SCHEMA (config.json's).

Usage: tools/check_resources.py [repo-root]
"""
import glob
import json
import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "library", "boreale-kit", "tools"))
import app_resources  # noqa: E402

# The texts a language rightly writes as English does: key -> its languages, or
# "*" for a name that is the same in all of them.
SAME_AS_ENGLISH_FILE = "tools/same_as_english.json"
# Pulka's own theme colours (View::setThemeColor, theme files) and image slots
# (Theme::addImageSlot, `image.<key>` in theme files): the prefixes they are
# under, documented for theme makers in docs/themes.md.
THEME_KEYS = ("pulka/dial/", "pulka/cover/")


class Rules(app_resources.AppRules):
    def catalogs_loaded(self, check):
        with open(f"{check.root}/{SAME_AS_ENGLISH_FILE}", encoding="utf-8") as f:
            self.same_as_english = json.load(f)
        # A catalog of the same name as one of Aurore's replaces it whole in the app: a
        # copy hides the texts Aurore adds later (English in every language).
        for path in glob.glob(f"{check.root}/resources/i18n/*/*.json"):
            lang, name = path.split("/")[-2:]
            if os.path.exists(f"{check.root}/library/aurore/resources/i18n/{lang}/{name}"):
                check.errors.append(f"resources/i18n/{lang}/{name} hides Aurore's catalog of that name: remove it")

    def translation(self, check, lang, cat):
        # Still in English: a value identical to en-US, unless it is listed as the
        # language's own word or has no word to translate ("v{}", "{}/100").
        for k in sorted(set(check.base) & set(cat)):
            allowed = self.same_as_english.get(k, [])
            listed = allowed == "*" or lang in allowed
            if str(cat[k]) != str(check.base[k]):
                if listed:
                    check.errors.append(f"{lang}: {k} is translated, but {SAME_AS_ENGLISH_FILE} says it reads "
                                        f"as in English (remove it there)")
            elif not listed and re.search(r"[A-Za-z]{2,}", str(check.base[k])):
                check.errors.append(f"{lang}: {k} is still in English (\"{cat[k]}\"): translate it, or list it in "
                                    f"{SAME_AS_ENGLISH_FILE} if {lang} really says it that way")

    def translations(self, check):
        for k, allowed in sorted(self.same_as_english.items()):
            if k not in check.base:
                check.errors.append(f"{SAME_AS_ENGLISH_FILE} lists {k}, which en-US does not have")
            for lang in sorted(set(allowed if allowed != "*" else []) - (set(check.catalogs) - {"en-US"})):
                check.errors.append(f"{SAME_AS_ENGLISH_FILE}: {k} names {lang}, which has no catalog")

    def code_key(self, check, key, path):
        if not key.startswith(THEME_KEYS):
            return False
        if f"`{key}`" not in app_resources.read(f"{check.root}/docs/themes.md"):
            check.errors.append(f"{path}: the theme key {key} is not in docs/themes.md")
        return True

    def dynamic_keys(self, check):
        # Every prefix a key is built under at runtime, with the values the code
        # can put after it: from the code's own list where there is one.
        # What slows a download, the storage by its name, and what to do about it (action/download_tips.cpp).
        SLOWED_BY = [v for v in check.returned_by("source/download/time_spent.cpp", "slow_name") if v != "storage"] + ["storage_card", "storage_internal"]
        SERVER_CHARTS = ("most-played", "rising", "most-installed", "most-downloaded")
        return {
            # The code's lists (the days, months, languages, themes and text sizes
            # are Aurore's Cadran's, in its own cadran.json).
            "tabs/": check.array_of("source/util/config.hpp", "START_TABS"),
            # The ＋ menu of the Horizon look: a line for each tab and one for the bell
            # (source/activity/shore_home.cpp).
            "sections/": check.array_of("source/util/config.hpp", "START_TABS") + ["notices"],
            "library/sort_values/": check.array_of("source/tab/shelf_choice.cpp", "CATALOGUE_WORDS") + check.array_of("source/tab/shelf_choice.cpp", "HOMEBREW_WORDS"),
            "logs/level_values/": check.array_of("source/util/config.hpp", "LOG_LEVELS"),
            "logs/detail_values/": check.array_of("source/util/config.hpp", "LOG_LEVELS"),
            "genres/": check.array_of("source/action/nlib_flow.hpp", "GENRES"),
            "themes/": check.array_of("source/action/nlib_flow.hpp", "THEMES"),
            "installed/order_values/": check.array_of("source/tab/shelf_choice.cpp", "LIBRARY_WORDS"),
            # Atlas' charts: a name, a line and a value each.
            "charts/names/": check.returned_by("source/library/charts.cpp", "chart_word"),
            "charts/lines/": check.returned_by("source/library/charts.cpp", "chart_word"),
            # A server gives no figure with its own.
            "charts/values/": [w for w in check.returned_by("source/library/charts.cpp", "chart_word") if w not in SERVER_CHARTS],
            "languages/": check.array_of("source/titledb/nlib.hpp", "NLIB_LANGUAGES"),
            # The categories of a homebrew source Pulka has a word for.
            "sources/category/": check.array_of("source/view/source_words.cpp", "KNOWN"),
            # Why a homebrew asks for care: a line, then what opens under it; "mark" for a sign not known here.
            "sources/care/": [v + end for v in check.array_of("source/homebrew/open_source.cpp", "DEEPS") for end in ("", "_text")] + ["mark"],
            "sources/grade/": check.array_of("source/view/source_words.cpp", "WORDS"),
            # A failed download's cause: every cause's name but those the Downloads
            # tab words otherwise (its own error, the unsigned content's line).
            "downloads/cause/": [v for v in check.returned_by("source/download/recovery.cpp", "cause_name") if v not in ("other", "unsigned")],
            "downloads/help/": [v for v in check.returned_by("source/download/recovery.cpp", "cause_name") if v not in ("other", "unsigned")],
            "downloads/spent/finding/": SLOWED_BY,
            "downloads/spent/advice/": check.returned_by("source/download/advice.cpp", "advice_name"),
            "downloads/spent/line/": check.returned_by("source/download/advice.cpp", "advice_name"),
            "downloads/spent/word/": [v for v in SLOWED_BY if v not in ("early", "nothing")],
        }

    def config(self, check):
        # The web simulator writes config.json's schema too: the same number.
        config_hpp = app_resources.read(f"{check.root}/source/util/config.hpp")
        schema_hpp = re.search(r"constexpr int\s+SCHEMA\s*=\s*(\d+);", config_hpp)
        schema_js = re.search(r"configSchema:\s*(\d+)", app_resources.read(f"{check.root}/web/app.js"))
        if not schema_hpp or not schema_js or schema_hpp.group(1) != schema_js.group(1):
            check.errors.append("web/app.js's configSchema is not config::SCHEMA (source/util/config.hpp)")


app_resources.main(Rules())

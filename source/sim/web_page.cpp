// What the web simulator's page (the kit's web/simulator.js) calls while Pulka
// runs, on the page's thread, between two frames (web/README.md).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <emscripten.h>

#include <cstring>

#include <aurore.hpp>

#include "core/sim_env.h"

// A PULKA_SIM_* variable changed without a restart: the ones read at each
// use (web/params.json's `live` entries) take it at their next read. An
// empty or null value removes it. Kept by core/sim_env.h, under its lock:
// the process environment, which other threads read, stays as it was.
extern "C" EMSCRIPTEN_KEEPALIVE int pulka_web_setenv(const char* name, const char* value)
{
    if (!name || std::strncmp(name, "PULKA_SIM_", 14) != 0) return 0;
    sim_env_set(name, value);
    return 1;
}

// The CJK font, fetched by the page after Pulka started (it is only
// waited for when the page is in Japanese, Korean or Chinese): added behind
// the Latin one, as Aurore does at start-up when it is there already.
extern "C" EMSCRIPTEN_KEEPALIVE int pulka_web_cjk_font(const char* path)
{
    NVGcontext* vg = aurore::Application::getNVGContext();
    if (!vg || !path || aurore::Application::getFont(aurore::FONT_CHINESE_SIMPLIFIED) != aurore::FONT_INVALID) return 0;
    if (!aurore::Application::loadFontFromFile(aurore::FONT_CHINESE_SIMPLIFIED, path)) return 0;
    nvgAddFallbackFontId(vg, aurore::Application::getFont(aurore::FONT_REGULAR), aurore::Application::getFont(aurore::FONT_CHINESE_SIMPLIFIED));
    aurore::Logger::info("Using {} font: {}", aurore::FONT_CHINESE_SIMPLIFIED, path);
    return 1;
}

// The smoke test (the kit's web_smoke.py) before a screenshot: 1 while Aurore
// holds the input, a screen still opening or closing.
extern "C" EMSCRIPTEN_KEEPALIVE int pulka_web_busy()
{
    return aurore::Application::isInputBlocks() ? 1 : 0;
}

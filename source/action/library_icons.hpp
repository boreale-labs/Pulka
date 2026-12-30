// library_icons — the covers of a library server's games: each icon read
// from the cache (cache_dir()/library_icons/, what data_cleanup empties),
// else fetched from the server (the credentials and the pin only for the
// server's own address; 1 MB at most) and kept there, then decoded, all off
// the UI thread: the UI thread only makes the pixels a texture of the view
// that shows them (aurore::Image::setImageFromRGBA), freed with it. One
// worker fetches them one after the other, in the order asked. An icon
// neither the server nor the title database has is asked of Nlib API
// (titledb/nlib) when config nlib_api allows it, kept in the same cache; a
// game it does not know is not asked again until Pulka starts again.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "action/library_flow.hpp"
#include "library/catalog.hpp"
#include "util/icon_decode.hpp"

namespace aurore
{
class Image;
}

namespace library_icons
{

// An image decoded: width × height RGBA pixels (the kit's util/icon_decode).
using Pixels = icon_decode::Pixels;
using Picture = std::shared_ptr<const Pixels>;   // nullptr: none
using Done = std::function<void(Picture)>;

// `picture` shown by `image`, a texture of its own (freed with it); false,
// and the image left as it was, when there is none.
bool show(aurore::Image* image, const Picture& picture);

// `done(picture)` on the UI thread, with a title's icon: from the first of
// its sources that has one, in the user's order (library/info_order: the
// title database, Nlib API, the servers). `done(nullptr)`: none has one, or
// the icon was dropped before it was fetched.
void local(uint64_t title_id, Done done, int max_w = 0, int max_h = 0);

// The same for a game of the console, `own` its icon there (nullptr: none),
// one source among the others; read last when turned off and nothing else
// has one.
void cover(uint64_t title_id, std::shared_ptr<const std::vector<uint8_t>> own, Done done, int max_w = 0, int max_h = 0);

// The icons a server's catalogue gives, in place of what it gave before.
// Several servers: the servers' order. UI thread.
void offer(const std::string& server_id, const std::vector<library::Item>& items);

// A picture at `url` (Nlib API's banner, a screenshot: no credentials, no
// pin), from the cache or fetched and kept there like an icon, made at most
// `max_w` × `max_h` (its proportions kept). Not dropped by drop_pending().
void picture(const std::string& url, int max_w, int max_h, Done done);

// An icon from the cache only (one a cover showed before), as get() gives
// it; `done(nullptr)` when it is not there.
void cached(const std::string& url, const Done& done, int max_w = 0, int max_h = 0);

// A JPEG or PNG already at hand (a game's icon from the console) decoded on
// aurore::async's queue, `done` on the UI thread (nullptr: not an image).
// local(), cached() and decode() take the bounds of the view that shows the
// cover (see `max_w`, `max_h` of picture()): the picture kept is made at
// most that large; 0, the default: as the source has it.
void decode(std::shared_ptr<const std::vector<uint8_t>> bytes, Done done, int max_w = 0, int max_h = 0);

// The icons asked and not fetched yet are not wanted any more (the covers
// were built again); the pictures stay.
void drop_pending();

}   // namespace library_icons

// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/together.hpp"

#include <algorithm>
#include <chrono>
#include <map>
#include <set>
#include <string_view>
#include <tuple>
#include <utility>

#include "util/klog.hpp"

namespace library
{
namespace
{
using File = std::pair<std::string_view, uint64_t>;   // a file's SHA-256 and size

// A game's packages, gathered from the servers that have it, the earliest first.
struct Gathered
{
    std::vector<Origin> bases, editions, updates, dlcs;
};

class Merge
{
  public:
    Merge(const std::vector<Shelf>& of, const std::function<int(const Item&)>& how) : shelves(of), use(how) {}

    OneShelf out;
    // Packages several servers have: the same file, or the same version in another file.
    size_t same_files = 0, other_files = 0;

    void run()
    {
        // Where each game is, the servers' order; and the files known by a title id
        std::map<uint64_t, std::vector<Origin>> where;   // Origin::item: the title's place
        std::set<File>                          files;
        for (size_t s = 0; s < this->shelves.size(); s++) {
            const std::vector<Title>& titles = *this->shelves[s].titles;
            for (size_t t = 0; t < titles.size(); t++)
                if (titles[t].id) where[titles[t].id].push_back({ s, t });
            for (const Item& it : this->shelves[s].catalog->items)
                if (it.title_id && !it.sha256.empty()) files.insert({ it.sha256, it.size });
            this->out.catalog.truncated |= this->shelves[s].catalog->truncated;
            this->out.catalog.skipped += this->shelves[s].catalog->skipped;
        }
        for (size_t s = 0; s < this->shelves.size(); s++) {
            const std::vector<Title>& titles = *this->shelves[s].titles;
            for (size_t t = 0; t < titles.size(); t++) {
                const Title& title = titles[t];
                if (!title.id) {
                    // A file nothing names: once, by what it holds
                    const Item* it = title.base < 0 ? nullptr : &this->at({ s, (size_t)title.base });
                    if (it && !it->sha256.empty() && !files.insert({ it->sha256, it->size }).second) continue;
                    this->add_as_is(s, title);
                    continue;
                }
                const std::vector<Origin>& at = where[title.id];
                if (at.front().catalogue != s || at.front().item != t) continue;   // done with the first server's
                if (at.size() == 1) this->add_as_is(s, title);
                else this->add_gathered(at);
                this->add_sheet(title.id, at);
            }
        }
    }

  private:
    const std::vector<Shelf>&              shelves;
    const std::function<int(const Item&)>& use;

    const Item& at(const Origin& o) const { return this->shelves[o.catalogue].catalog->items[o.item]; }

    size_t add(const Origin& o)
    {
        this->out.catalog.items.push_back(this->at(o));
        this->out.from.push_back(o);
        return this->out.from.size() - 1;
    }

    void add_as_is(size_t shelf, const Title& t)
    {
        Title copy;
        copy.id = t.id;
        copy.name = t.name;
        copy.size = t.size;
        if (t.base >= 0) copy.base = (long)this->add({ shelf, (size_t)t.base });
        if (t.edition >= 0) copy.edition = (long)this->add({ shelf, (size_t)t.edition });
        for (const size_t i : t.updates) copy.updates.push_back(this->add({ shelf, i }));
        for (const size_t i : t.dlcs) copy.dlcs.push_back(this->add({ shelf, i }));
        this->out.titles.push_back(std::move(copy));
        this->out.first.push_back(shelf);
    }

    // The best of `all`, each `key` once: what the console can use, its newest, the earliest server's.
    template <typename Key>
    std::vector<Origin> once(const std::vector<Origin>& all, bool usable, Key key)
    {
        std::vector<Origin>                     kept;
        std::map<decltype(key(Item())), size_t> by_key;
        const auto                              worth = [this](const Item& it) { return std::tuple(this->use(it), it.has_version, it.version); };
        for (const Origin& o : all) {
            const Item& it = this->at(o);
            if (usable && !this->use(it)) continue;
            const auto [known, fresh] = by_key.try_emplace(key(it), kept.size());
            if (fresh) {
                kept.push_back(o);
                continue;
            }
            const Item& had = this->at(kept[known->second]);
            if (!it.sha256.empty() && it.sha256 == had.sha256 && it.size == had.size) this->same_files++;
            else if (it.has_version == had.has_version && it.version == had.version) this->other_files++;
            if (worth(it) > worth(this->at(kept[known->second]))) kept[known->second] = o;
        }
        return kept;
    }

    void add_gathered(const std::vector<Origin>& places)
    {
        Gathered     all;
        const Title* named = nullptr;   // by the first server that has the game itself
        for (const Origin& p : places) {
            const Title& t = (*this->shelves[p.catalogue].titles)[p.item];
            if (!named || (named->base < 0 && t.base >= 0)) named = &t;
            if (t.base >= 0) all.bases.push_back({ p.catalogue, (size_t)t.base });
            if (t.edition >= 0) all.editions.push_back({ p.catalogue, (size_t)t.edition });
            for (const size_t i : t.updates) all.updates.push_back({ p.catalogue, i });
            for (const size_t i : t.dlcs) {
                // group_titles() puts a second dump of the game with its add-ons
                const Origin o{ p.catalogue, i };
                (base_of(this->at(o).title_id) == this->at(o).title_id ? all.bases : all.dlcs).push_back(o);
            }
        }
        bool usable = false;
        for (const std::vector<Origin>* list : { &all.bases, &all.editions, &all.updates, &all.dlcs })
            usable |= std::ranges::any_of(*list, [this](const Origin& o) { return this->use(this->at(o)) > 0; });

        Title t;
        t.id = named->id;
        t.name = named->name;
        const auto put = [this, &t](const Origin& o) {
            t.size += this->at(o).size;
            return this->add(o);
        };
        for (const Origin& o : this->once(all.bases, usable, [](const Item&) { return 0; })) t.base = (long)put(o);
        for (const Origin& o : this->once(all.editions, usable, [](const Item&) { return 0; })) t.edition = (long)put(o);
        for (const Origin& o : this->once(all.updates, usable, [](const Item& it) { return std::pair(it.has_version, it.version); }))
            t.updates.push_back(put(o));
        for (const Origin& o : this->once(all.dlcs, usable, [](const Item& it) { return it.title_id; })) t.dlcs.push_back(put(o));
        const std::vector<Item>& items = this->out.catalog.items;
        std::ranges::stable_sort(t.updates, [&items](size_t a, size_t b) { return items[a].version > items[b].version; });
        sort_folded(t.dlcs, [&items](size_t i) -> const std::string& { return items[i].name; });
        this->out.titles.push_back(std::move(t));
        this->out.first.push_back(places.front().catalogue);
    }

    // Its picture and its text: each the first server's that gives one.
    void add_sheet(uint64_t id, const std::vector<Origin>& places)
    {
        Sheet sheet;
        for (const Origin& p : places) {
            const auto& sheets = this->shelves[p.catalogue].catalog->sheets;
            const auto  it = sheets.find(id);
            if (it == sheets.end()) continue;
            if (sheet.banner_url.empty()) sheet.banner_url = it->second.banner_url;
            if (sheet.summary.empty()) sheet.summary = it->second.summary;
        }
        if (!sheet.banner_url.empty() || !sheet.summary.empty()) this->out.catalog.sheets.emplace(id, std::move(sheet));
    }
};
}   // namespace

bool same_package(const Item& a, const Item& b)
{
    if (!a.sha256.empty() && a.sha256 == b.sha256 && a.size == b.size) return true;
    return a.title_id && a.title_id == b.title_id && a.has_version && b.has_version && a.version == b.version && a.kind == b.kind &&
           a.format == b.format;
}

OneShelf together(const std::vector<Shelf>& shelves, const std::function<int(const Item&)>& use)
{
    const auto t0 = std::chrono::steady_clock::now();
    Merge      merge(shelves, use);
    merge.run();
    klog::debug("library", "{} catalogue(s) together: {} item(s), {} title(s) in {} ms", shelves.size(), merge.out.catalog.items.size(),
                merge.out.titles.size(),
                (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    klog::debug("library", "packages on several servers: {} the same file, {} the same version in another file", merge.same_files, merge.other_files);
    return std::move(merge.out);
}

OneShelf apart(const std::vector<Shelf>& shelves)
{
    OneShelf out;
    size_t   items = 0, titles = 0;
    for (const Shelf& shelf : shelves) {
        items += shelf.catalog->items.size();
        titles += shelf.titles->size();
    }
    out.catalog.items.reserve(items);
    out.from.reserve(items);
    out.titles.reserve(titles);
    out.first.reserve(titles);
    for (size_t s = 0; s < shelves.size(); s++) {
        const Catalog& catalog = *shelves[s].catalog;
        const size_t   start = out.catalog.items.size();
        out.catalog.items.insert(out.catalog.items.end(), catalog.items.begin(), catalog.items.end());
        for (size_t i = 0; i < catalog.items.size(); i++) out.from.push_back({ s, i });
        for (Title t : *shelves[s].titles) {
            if (t.base >= 0) t.base += (long)start;
            if (t.edition >= 0) t.edition += (long)start;
            for (size_t& i : t.updates) i += start;
            for (size_t& i : t.dlcs) i += start;
            t.sections.clear();   // its server's own
            out.titles.push_back(std::move(t));
            out.first.push_back(s);
        }
        out.catalog.truncated |= catalog.truncated;
        out.catalog.skipped += catalog.skipped;
        klog::verbose("library", "apart: catalogue {}, {} item(s), {} title(s)", s, catalog.items.size(), shelves[s].titles->size());
    }
    return out;
}

size_t place_apart(const std::vector<size_t>& first, size_t title)
{
    return title - (size_t)(std::ranges::lower_bound(first, first[title]) - first.begin());
}

}   // namespace library

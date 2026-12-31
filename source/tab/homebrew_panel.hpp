// HomebrewPanel — the homebrew library servers offer, each once (SPEC.md § 8,
// action/homebrew_flow), and that of the open sources (action/source_flow:
// Bivouac, and those added), side by side as tiles in a box a tab gives it
// (the Catalogue's "Homebrew" view): icon, name, then what stands out of it:
// an update, that the console has it, whether it acts on the system, its grade or its
// version, and where it is from when it is not Bivouac. On a Switch 2, a
// server's listed for the Switch 1 alone come last, under their own heading.
// The same project in
// two places is two tiles. The ones a search or a category keeps; a line says
// where the reading stands. A on a server's: its sheet, to install it, update
// it, install it again or remove it (a path that needs consent is asked
// first), and for a port to look for its game data on the SD card. On a
// source's: its page (activity/homebrew_activity).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <aurore.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/homebrew_flow.hpp"
#include "action/source_flow.hpp"
#include "lantern_kit/servers.hpp"
#include "view/type_to_find.hpp"

class GameTile;
class ToolChip;

// The "Show" pill both tabs carry: the games, or the homebrew, of a server.
namespace homebrew_kind {
// The pill in step with the choice (`homebrew`: the homebrew is shown).
void show(ToolChip* chip, bool homebrew);
// Asks which of the two to show; `then` gets true for the homebrew.
void pick(bool homebrew, std::function<void(bool)> then);
}

class HomebrewPanel
{
  public:
    // The tiles go in `host`, the reading's state in `status`.
    HomebrewPanel(aurore::Box* tiles_box, aurore::Label* status_label);
    ~HomebrewPanel();

    // `Best`: as the scale of the sources says, the servers' after them.
    enum class Order { Name, Updates, Largest, Best, Newest };
    // A homebrew's HOME menu icon on the console, as the Library gives them.
    struct Title
    {
        uint64_t                                    id = 0;
        std::string                                 name;
        std::shared_ptr<const std::vector<uint8_t>> icon;   // a JPEG, nullptr when none
    };
    // What to show: the homebrew of `servers`, read first when it was not, one server after the
    // other, and of the sources turned on (`sources`; only the one at `source` when it is set).
    struct What
    {
        std::vector<lantern_kit::Server> servers;
        bool                             sources = true;
        std::string                      source;
        std::string                      query;       // in the name, or in what a source says of it
        std::string                      category;    // of the sources', "" all
        bool                             installed_only = false;
        std::vector<Title>               titles;   // with `installed_only`: listed too, unless one of the same name is
        Order                            order = Order::Name;
    };
    // Built again only when it changed.
    void show(What wanted);
    // The sheet of the entry a server lists as `id`, once their homebrew is read.
    void open(const std::string& id);
    // Reads the servers again.
    void reload();
    // How many are shown.
    size_t count() const { return this->items.size(); }
    // Its tiles, for the letters typed in the tab.
    TypeToFind::Rows find_rows();

    using Data = std::shared_ptr<const homebrew_flow::Loaded>;

    // A tile: a server's (`index` in data->list.items), a source's, or one the console has that
    // its source has no longer.
    struct Item
    {
        enum class From { Server, Source, Gone, Title };
        From             from = From::Server;
        size_t           index = 0;
        source_flow::Data source;
        std::string      key, name, version, icon, date;   // `key`: what it is, whatever is read again
        std::string      author, summary;                  // a server's: a source's are in `row`
        std::string      place;                            // where it is from, when it is worth saying: not Bivouac's
        uint64_t         size = 0;
        uint64_t         title_id = 0;                     // a Title's
        std::shared_ptr<const std::vector<uint8_t>> art;   // its icon
        int              state = 0;       // 0 new, 1 installed, 2 an update, 3 put there by hand
        bool             apart = false;   // a server's, listed for the Switch 1 alone, on a Switch 2
        const open_source::Row* row = nullptr;   // in `source`
        // Whether there is something of it to install: the very file put there by hand is only to follow.
        bool offers() const;
    };
    // Beside a pane that says the one under the focus (activity/shore_shelf): `columns` of the look's
    // covers, from the panel's own left side; `told` gets the item, nullptr when none is shown.
    void beside(int columns, std::function<void(const Item*)> told);
    // The one under the focus: what the pane's keys do.
    void open_current() { this->open_tile(this->current); }
    void take_current();

  private:

    // Reads the next one not read yet and shows what there is; false when each was.
    bool load_next();
    bool reading() const { return this->waiting || (this->what.sources && source_flow::loading()); }
    void take();   // what was read of them
    std::vector<Item> gather() const;
    std::string       state_line(const std::vector<Item>& shown) const;
    void rebuild();
    void keep_column();   // Up and Down go to the row beside at the same place
    void add_tiles();   // more of them, as the focus nears the last one built
    void open_asked();
    GameTile* make_tile(size_t at);
    void open_tile(size_t at);
    void open_item(size_t index);
    void open_gone(const std::string& key, const std::string& name);
    void install(const Data& from, size_t index);
    void remove(const std::string& id);
    void check_data(const Data& from, size_t index);
    // The entries with an update, installed one after the other: the servers', then the sources'.
    void update_all();
    void update_step(const Data& from, const std::shared_ptr<std::vector<size_t>>& todo, size_t at, size_t done);
    void update_sources(size_t done);   // `done`: of the servers', installed before them

    void tell();   // the pane, of the one under the focus

    std::function<void(const Item*)> told;
    int            columns = 0;   // 0: as many as a tab takes
    size_t         current = 0;   // the item under the focus, or the last one that had it
    aurore::Box*   host;
    aurore::Label* status;
    ui::Alive      alive = ui::make_alive();
    ui::Alive      tiles_alive;   // the tiles of the last rebuild()

    What                               what;
    std::map<std::string, std::string> unread;   // the servers that could not be read, by id: in words
    std::set<std::string>              closed;   // of these, the ones in maintenance: read again when it is over
    std::string            built_key;
    std::string            wanted;   // open()'s, until the homebrew is read
    bool                   waiting = false;
    bool                   asked = false;   // the sources, by this panel
    Data                   data;
    std::vector<Item>      items;    // those shown, in order
    std::vector<GameTile*> tiles;    // those built, the first of `items`
    size_t                 split = 0;   // where those shown apart begin; items.size() when none is
    aurore::Box*           last_row = nullptr;   // of the tiles built
    aurore::Box*           box = nullptr;
    int                    generation = 0;   // an icon on its way finds its tile gone
    int                    listener = 0;
};

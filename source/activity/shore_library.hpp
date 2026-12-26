// ShoreLibrary — the Library in the "horizon" look: the games on the console,
// each with its version, or in amber what a server has more of it. Pills: all
// of them, those with something to get, the homebrew installed, and "…" for
// what is done now and then (read again, covers or lines, export). − sorts and
// filters, Ⓨ searches every server. As the Library tab (tab/library_tab), whose
// choices it shares (tab/shelf_choice).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "activity/shore_shelf.hpp"

class ShoreLibrary : public ShoreShelf
{
  public:
    ShoreLibrary(shore_parts::Home home, horizon_scene::Canvas& canvas, horizon_scene::Scene& scene);
    ~ShoreLibrary() override;

    void refresh() override;

  protected:
    void        make_chips() override;
    std::string line_of(const Entry& e, const char** ink) const override;
    void        open_page(const Entry& e) override;
    void        search() override;
    void        sort_and_filter() override;
    void        reload();
    void        built(const std::vector<uint64_t>& ids) override;

  private:
    void                read();
    void                present();
    std::vector<size_t> select() const;
    void                facts_came();
    void                open_menu();
    void                export_games() const;

    std::string key;
    int         nlib_listener = 0;
    int         installed_listener = 0;
};

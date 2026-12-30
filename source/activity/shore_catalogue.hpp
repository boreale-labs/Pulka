// ShoreCatalogue — the Catalogue in the "horizon" look: the games of the
// library servers, every one's together, each game once with the packages of
// all of them, or a row a server, or one server's (tab/shelf_servers). Pills:
// the servers (their menu), every game, those the console has not, the
// homebrew, and "…" for the sections, the charts and to read again. What is
// searched (Ⓨ), the section and the filter chosen are pills too, while they are
// set. − sorts and filters. As the Catalogue tab (tab/catalogue_tab), whose
// choices it shares (tab/shelf_choice). Without a server, the way to a first one.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "activity/shore_shelf.hpp"
#include "tab/shelf_servers.hpp"

class ShoreCatalogue : public ShoreShelf
{
  public:
    ShoreCatalogue(shore_parts::Home home, horizon_scene::Canvas& canvas, horizon_scene::Scene& scene);
    ~ShoreCatalogue() override;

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
    std::string           state_key() const;    // what is shown depends on
    void                  read();
    void                  present();
    std::vector<size_t>   select() const;
    bool                  needs_facts() const;
    std::vector<uint64_t> ids() const;          // the games', each once
    void                  show_genres(const std::vector<size_t>& games);
    void                  show_servers(const std::vector<size_t>& games);
    void                  facts_came();
    void                  open_menu();
    void                  pick_section();

    ShelfServers                servers;
    std::vector<library::Title> titles;   // of `all`, in the same order
    std::string                 key;
    int                         nlib_listener = 0, maintenance_listener = 0;
    uint32_t sources_seen = 0;   // nlib_flow::generation() of the list shown
};

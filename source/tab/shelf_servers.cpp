// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/shelf_servers.hpp"

#include <algorithm>
#include <format>
#include <set>
#include <utility>

#include "action/insights.hpp"
#include "action/maintenance_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "activity/without_server_screen.hpp"
#include "kit_text.hpp"
#include "library/server_reason.hpp"
#include "tab/server_menu.hpp"
#include "tab/shelf_choice.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace
{
shelf_choice::Catalogue& choice()
{
    return shelf_choice::catalogue();
}

ShelfServers::Unread unread_for(const std::string& reason)
{
    if (reason.empty()) return { "pulka/library/not_trusted"_i18n };
    if (library::terms_owed(reason)) return { .text = library_flow::reason_text(reason), .terms = true };
    return { library_flow::reason_text(reason), library::reason_key(reason) == library::NO_ANSWER, library::in_maintenance(reason) };
}

// It does not answer, and its mirrors may give what it was last seen with.
ShelfServers::Unread away_for(const lantern_kit::Server& server, const std::string& reason)
{
    ShelfServers::Unread out = unread_for(reason);
    if (const std::string said = without_server_screen::short_text(server); !said.empty()) {
        out.text = said;
        out.kept = without_server_screen::full_text(server);
    }
    return out;
}

std::string maintenance_of(const lantern_kit::Server& server)
{
    const std::string said = maintenance_flow::sentence(server);
    return said.empty() ? kit_text::str("maintenance/now") : said;
}
}   // namespace

ShelfServers::ShelfServers(std::function<void()> on_change, std::function<bool()> front) : changed(std::move(on_change)), in_front(std::move(front)) {}

ShelfServers::~ShelfServers()
{
    *this->alive = false;
}

std::string ShelfServers::Unread::line() const
{
    if (!this->kept.empty()) return this->kept;
    return this->maintenance || this->terms ? this->text : aurore::getStr("pulka/library/failed", this->text);
}

const lantern_kit::Server* ShelfServers::alone() const
{
    if (const lantern_kit::Server* s = lantern_kit::find_server(this->servers, choice().server_id)) return s;
    return this->servers.size() == 1 ? &this->servers.front() : nullptr;
}

bool ShelfServers::by_server() const
{
    return choice().by_server && this->servers.size() > 1 && !this->alone();
}

size_t ShelfServers::order() const
{
    return this->by_server() && choice().order == shelf_choice::SHELVES ? 0 : choice().order;
}

bool ShelfServers::sections() const
{
    return this->alone() && this->data && this->data->fetch.catalog.sections.size() > 1;
}

size_t ShelfServers::different(const std::vector<size_t>& of) const
{
    if (!this->data || !this->data->apart) return of.size();
    std::set<uint64_t> ids;
    size_t             unnamed = 0;
    for (const size_t i : of)
        if (const uint64_t id = this->data->titles[i].id) ids.insert(id);
        else unnamed++;
    return ids.size() + unnamed;
}

void ShelfServers::refresh()
{
    this->servers = lantern_kit::load_servers();
    const lantern_kit::Server* one = this->alone();
    std::vector<const lantern_kit::Server*> next;
    this->loaded = 0;
    for (const lantern_kit::Server& s : this->servers) {
        if (one && s.id != one->id) continue;
        if (const auto it = this->failed.find(s.id); it != this->failed.end() && it->second.maintenance) {
            if (maintenance_flow::closed(s)) it->second.text = maintenance_of(s);   // its end may have moved
            else this->failed.erase(it);
        }
        // Agreed to from the setting, or a while ago: asked again
        if (const auto it = this->failed.find(s.id); it != this->failed.end() && it->second.terms && library_flow::failed(s.id).empty() &&
                                                     !this->asked.contains(s.id))
            this->failed.erase(it);
        if (library_flow::loaded(s.id)) {
            this->loaded++;
            // As kept, and its maintenance is over: read again, once, these games shown until it is
            const std::string lately = library_flow::loaded(s.id)->away ? library_flow::failed(s.id) : "";
            if (!library_flow::stale(s)) this->failed.erase(s.id);
            else if (!lately.empty()) this->failed[s.id] = away_for(s, lately);   // silent a moment ago
            else if (!this->failed.contains(s.id)) next.push_back(&s);
            continue;
        }
        if (this->failed.contains(s.id)) continue;
        // Silent a moment ago (the start asked it): the others are not kept waiting for it again
        if (const std::string reason = one ? "" : library_flow::failed(s.id); !reason.empty()) {
            klog::debug("catalogue", "a server that failed a moment ago is not asked again");
            this->failed[s.id] = unread_for(reason);
            continue;
        }
        next.push_back(&s);
    }
    this->data = one ? library_flow::loaded(one->id) : this->by_server() ? library_flow::apart() : library_flow::together();
    klog::debug("catalogue", "{} server(s), {}, {} read, {} could not be, {} to read", this->servers.size(),
                one ? "one shown" : this->by_server() ? "a row each" : "together", this->loaded, this->failed.size(), next.size());
    for (const lantern_kit::Server* s : next)
        if (!this->asked.contains(s->id)) this->ask(*s);
}

void ShelfServers::ask(const lantern_kit::Server& server)
{
    this->asked.insert(server.id);
    klog::debug("catalogue", "a catalogue asked, {} in all", this->asked.size());
    library_flow::load(server, ui::guarded(this->alive, [this, id = server.id](const Loaded& l, const std::string& reason) {
        this->asked.erase(id);
        if (l && l->away) {
            klog::info("catalogue", "a server does not answer: its games as last read");
            this->failed[id] = away_for(l->server, reason);
        }
        if (!l) {
            if (library::in_maintenance(reason)) klog::info("catalogue", "catalogue not loaded: its server is in maintenance");
            else klog::warn("catalogue", "catalogue not loaded: {}", reason.empty() ? "not trusted" : reason);
            this->failed[id] = unread_for(reason);
        }
        insights::refresh();
        this->changed();
        if (!l && reason == library::TERMS_HELD && this->in_front()) this->show_terms(id, false);
    }), this->alone() ? library_flow::Ask::Always : library_flow::Ask::Once);
}

void ShelfServers::show_terms(const std::string& id, bool asked_for)
{
    for (const lantern_kit::Server& s : lantern_kit::load_servers())
        if (s.id == id)
            server_sharing_flow::held(s, asked_for, ui::guarded(this->alive, [this, id]() { this->again(id); }));
}

void ShelfServers::see_terms(const std::string& id)
{
    klog::info("catalogue", "what a server requires asked for");
    this->show_terms(id, true);
}

std::string ShelfServers::terms_server() const
{
    const lantern_kit::Server* one = this->alone();
    for (const lantern_kit::Server& s : this->servers)
        if (const Unread* u = this->unread(s.id); u && u->terms && (!one || one->id == s.id)) return s.id;
    return "";
}

std::string ShelfServers::terms_note() const
{
    const std::string id = this->terms_server();
    for (const lantern_kit::Server& s : this->servers)
        if (s.id == id)
            return kit_text::str(lantern_kit::away_for_service(s.uid) ? "services/away"
                                 : lantern_kit::stays_away(s.uid)     ? "terms/away"
                                                                      : "terms/line_held",
                                 s.name);
    return "";
}

const ShelfServers::Unread* ShelfServers::unread(const std::string& id) const
{
    const auto it = this->failed.find(id);
    return it == this->failed.end() ? nullptr : &it->second;
}

std::string ShelfServers::no_games() const
{
    const lantern_kit::Server* one = this->alone();
    std::string                why;
    size_t                     shown = 0;
    for (const lantern_kit::Server& s : this->servers) {
        if (one && one->id != s.id) continue;
        const auto l = library_flow::loaded(s.id);
        if (!l) return "";
        why = library_flow::no_games_text(*l);
        if (why.empty()) return "";
        shown++;
    }
    return shown > 1 ? "pulka/library/no_games_any"_i18n : why;
}

const ShelfServers::Unread* ShelfServers::first_unread() const
{
    const lantern_kit::Server* one = this->alone();
    const Unread*              waits = nullptr;
    for (const lantern_kit::Server& s : this->servers)
        if (!one || one->id == s.id)
            if (const Unread* u = this->unread(s.id)) {
                if (!u->maintenance) return u;
                if (!waits) waits = u;
            }
    return waits;
}

std::vector<lantern_kit::Server> ShelfServers::closed() const
{
    const lantern_kit::Server*       one = this->alone();
    std::vector<lantern_kit::Server> out;
    for (const lantern_kit::Server& s : this->servers)
        if ((!one || one->id == s.id) && maintenance_flow::closed(s)) out.push_back(s);
    return out;
}

std::vector<lantern_kit::Server> ShelfServers::away() const
{
    const lantern_kit::Server*       one = this->alone();
    std::vector<lantern_kit::Server> out;
    for (const lantern_kit::Server& s : this->servers)
        if (const Unread* u = this->unread(s.id); u && !u->kept.empty() && (!one || one->id == s.id)) out.push_back(s);
    return out;
}

std::string ShelfServers::why() const
{
    const lantern_kit::Server* one = this->alone();
    std::string                out;
    for (const lantern_kit::Server& s : this->servers)
        if (const Unread* u = this->unread(s.id); u && (!one || one->id == s.id))
            out += (out.empty() ? "" : "\n") + (one ? "" : s.name + " · ") + u->line();
    return out;
}

std::string ShelfServers::key() const
{
    const lantern_kit::Server* one = this->alone();
    std::string out = std::format("{} {} {} {}|", one ? one->id : "", this->by_server(), this->asked.size(), (const void*)this->data.get());
    for (const lantern_kit::Server& s : this->servers) out += s.id + " " + s.name + "\n";
    for (const auto& [id, u] : this->failed) out += id + u.text;
    for (const lantern_kit::Server& s : this->closed()) out += s.id + maintenance_flow::sentence_and_words(s);
    return out;
}

// ---- Chosen

void ShelfServers::choose(const std::string& id, bool apart)
{
    klog::info("catalogue", "shown: {}", !id.empty() ? "one server" : apart ? "a row a server" : "every server together");
    choice().choose_servers(id, apart);
    if (!id.empty()) this->failed.erase(id);
    this->changed();
}

void ShelfServers::look_at(const std::string& id)
{
    klog::info("catalogue", "one server's games looked at");
    choice().choose_section("");
    choice().server_id = id;
    this->changed();
}

void ShelfServers::again()
{
    if (this->reading() || library_flow::loading()) {
        klog::debug("catalogue", "not read again: a catalogue is being read");
        return;
    }
    const lantern_kit::Server* one = this->alone();
    for (const lantern_kit::Server& s : this->servers)
        if (!one || one->id == s.id) library_flow::forget(s.id);
    this->failed.clear();
    this->changed();
}

void ShelfServers::again(const std::string& id)
{
    klog::info("catalogue", "a server that could not be read is asked again");
    library_flow::forget(id);
    this->failed.erase(id);
    this->changed();
}

void ShelfServers::saved(const std::string& id)
{
    klog::info("catalogue", "server saved or removed: {}", id.empty() ? "removed" : "saved");
    // One shown alone gives way to the one just saved; every one shown, it joins them
    if (!choice().server_id.empty() || this->servers.empty()) choice().choose_servers(id, choice().by_server);
    this->failed.clear();
    this->changed();
    insights::refresh();
}

void ShelfServers::access_changed(const std::string& id, bool signed_in)
{
    klog::info("catalogue", "a server's access changed: {}", signed_in ? "signed in again" : "signed out");
    // Signed out on purpose: said in place, rather than asked to sign in
    this->failed.erase(id);
    if (!signed_in) this->failed[id] = { "pulka/pairing/not_paired"_i18n };
    this->changed();
}

void ShelfServers::open_menu(size_t shown)
{
    const lantern_kit::Server* one = this->alone();
    server_menu::Menu          menu;
    if (const std::string owed = this->terms_server(); !owed.empty())
        if (const lantern_kit::Server* s = lantern_kit::find_server(this->servers, owed))
            menu.terms = { s->id, s->name, ui::guarded(this->alive, [this, owed]() { this->see_terms(owed); }) };
    menu.servers = this->servers;
    menu.shown = one ? one->id : "";
    menu.by_server = this->by_server();
    // How it answers and what it has to say, once read
    if (one) menu.about = one->name;
    // Planned or under way
    if (const std::string said = one ? maintenance_flow::sentence(*one) : ""; !said.empty()) menu.about += "\n" + said;
    if (one && this->data) {
        menu.data = this->data;
        const lantern_app::Fetched& f = this->data->fetch;
        menu.about += "\n" + aurore::getStr(f.on_lan ? "pulka/library/count_lan" : "pulka/library/count_wan", shown, this->data->titles.size());
        if (f.catalog.truncated) menu.about += "\n" + "pulka/library/truncated"_i18n;
        if (!f.catalog.motd.empty()) menu.about += "\n" + f.catalog.motd;
    }
    // Each one's line says how many games it has, or why none
    for (const lantern_kit::Server& s : this->servers) {
        if (const Unread* u = this->unread(s.id)) {
            const Loaded l = u->kept.empty() ? nullptr : library_flow::loaded(s.id);
            menu.said[s.id] = { l ? library_flow::games_count(l->titles.size()) + " · " + u->text : u->text, !u->maintenance };
            if (l && !one) menu.read.push_back(l);
        }
        else if (const Loaded l = library_flow::loaded(s.id)) {
            const std::string said = maintenance_flow::sentence(s);
            menu.said[s.id] = { said.empty() ? library_flow::games_text(*l, l->titles.size()) : library_flow::games_count(l->titles.size()) + " · " + said, false };
            if (!one) menu.read.push_back(l);
        }
    }
    if (const Loaded all = library_flow::together()) menu.said[""] = { library_flow::games_count(all->titles.size()), false };
    if (one && (!this->data || !this->away().empty()) && this->closed().empty())   // else said above
        if (const std::string because = this->why(); !because.empty()) menu.about += "\n" + because;
    menu.choose = ui::guarded(this->alive, [this](const std::string& id, bool apart) { this->choose(id, apart); });
    menu.saved = ui::guarded(this->alive, [this](const std::string& id) { this->saved(id); });
    menu.access_changed = ui::guarded(this->alive, [this](const std::string& id, bool signed_in) { this->access_changed(id, signed_in); });
    menu.reload = ui::guarded(this->alive, [this]() { this->again(); });
    server_menu::open(std::move(menu));
}

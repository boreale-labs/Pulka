// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/server_screen_flow.hpp"
#include "action/servers_flow.hpp"
#include "action/download_actions.hpp"

#include <algorithm>
#include <format>
#include <memory>

#include <aurore/cadran/ui/cadran_modal.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/download_tips.hpp"
#include "action/installed_flow.hpp"
#include "action/library_flow.hpp"
#include "action/maintenance_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "kit_text.hpp"
#include "action/progress_dialog.hpp"
#include "action/safe_sheet.hpp"
#include "action/space_logic.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/title_id.hpp"
#include "view/line_text.hpp"
#include "view/time_spent_card.hpp"

using namespace aurore::literals;

namespace download_actions
{

namespace
{
const download::Job* job_of(const std::string& job_id)
{
    for (const download::Job& j : download_flow::jobs())
        if (j.id == job_id) return &j;
    return nullptr;
}

}   // namespace

// Kept up to date while it is open.
void open_time_spent(const std::string& job_id)
{
    const download::Job* j = job_of(job_id);
    if (!j) {
        klog::debug("downloads", "time spent: job gone");
        return;
    }
    struct Card final : TimeSpentCard
    {
        Card(const download::Job& job) : TimeSpentCard(job)
        {
            listener = download_flow::listen(ui::guarded(alive, [this, id = job.id]() {
                if (const download::Job* now = job_of(id)) this->set(*now);
            }));
        }
        ~Card() override
        {
            download_flow::unlisten(listener);
            *alive = false;
        }
        std::shared_ptr<bool> alive = std::make_shared<bool>(true);
        int                   listener = 0;
    };
    auto* dialog = cadran::make_dialog(new Card(*j));
    // Only where one shows: the way to be rid of them is on it.
    const bool tips = !download_tips::line(*j).empty();
    if (tips)
        dialog->addButton("pulka/downloads/spent/no_line"_i18n, []() {
            download_tips::show(false);
            ui::notify("pulka/downloads/spent/no_line_done"_i18n, ui::Toast::Done);
        });
    dialog->addButton("hints/ok"_i18n, []() {});
    cadran::style_dialog(dialog);
    // A right after opening it closes it, and hides nothing.
    if (tips)
        if (aurore::View* ok = dialog->getView("aurore/dialog/button2")) dialog->setLastFocusedView(ok);
    dialog->open();
}

namespace
{
// A download that stopped for lack of room: the games played least recently that would free enough, as
// a suggestion ("" when it cannot be worked out, or room is not what is missing).
std::string space_hint(const download::Job& j)
{
    const auto                  games = installed_flow::games();
    const installed_flow::Space space = installed_flow::space();
    if (!games || !space.known) {
        klog::debug("downloads", "space hint: games or space unknown");
        return "";
    }
    const uint64_t whole = j.total ? j.total : j.size;
    if (whole == 0) return "";
    const uint64_t missing = space_logic::shortfall(space.free, whole > j.done ? whole - j.done : whole);
    if (missing == 0) return "";
    klog::debug("downloads", "space hint: {} byte(s) missing of {} free", missing, space.free);
    std::vector<space_logic::Candidate> candidates;
    std::vector<const installed_flow::Game*> shown;
    for (const installed_flow::Game& g : *games) {
        if (!g.game.base) continue;
        space_logic::Candidate c;
        c.id = g.game.id;
        c.size = g.size;
        c.last_played = g.last_played;
        c.play_s = g.play_s;
        c.keep = g.game.id == j.game_id;   // the game being installed stays
        candidates.push_back(c);
        shown.push_back(&g);
    }
    const space_logic::Plan plan = space_logic::plan(missing, candidates);
    klog::debug("downloads", "space hint: {} candidate(s), plan of {} game(s), enough {}", candidates.size(), plan.picks.size(),
                plan.enough);
    if (!plan.enough) return "";
    constexpr size_t MAX_NAMED = 5;
    std::string      names;
    for (size_t k = 0; k < plan.picks.size() && k < MAX_NAMED; k++) {
        const installed_flow::Game& g = *shown[plan.picks[k]];
        if (!names.empty()) names += ", ";
        names += (g.name.empty() ? title_id::text(g.game.id) : g.name) + " (" + progress_dialog::mb_text(g.size) + " MB)";
    }
    if (plan.picks.size() > MAX_NAMED) names += ", …";
    return "\n\n" + aurore::getStr("pulka/downloads/space_hint", progress_dialog::mb_text(missing), names);
}
}   // namespace

std::string running_text(const download_flow::Live& l)
{
    const int   percent = l.total ? (int)std::min<uint64_t>(100, l.done * 100 / l.total) : 0;
    if (l.converting) return aurore::getStr("pulka/downloads/converting", percent);
    std::string text = aurore::getStr("pulka/downloads/progress", percent, library_flow::size_text(l.done),
                                    library_flow::size_text(l.total));
    if (l.speed > 0) text += " · " + aurore::getStr("pulka/downloads/speed", library_flow::size_text((uint64_t)l.speed));
    if (l.eta) text += " · " + aurore::getStr("pulka/downloads/eta", ui::fmt_duration((uint64_t)*l.eta));
    return text;
}

std::string short_duration(double seconds)
{
    const uint64_t s = seconds > 0 ? (uint64_t)seconds : 0;
    return s < 60 ? aurore::getStr("pulka/downloads/seconds", s) : ui::fmt_duration(s);
}

std::string cause_text(const download::Job& j)
{
    const download::Cause c = download::cause_of(j.error, j.unsigned_content);
    if (c == download::Cause::Unsigned) return "pulka/downloads/state_unsigned"_i18n;
    const std::string why = c == download::Cause::Other ? j.error : aurore::getStr(std::string("pulka/downloads/cause/") + download::cause_name(c));
    const double      in = download_flow::retry_in(j);
    if (in >= 0) return aurore::getStr("pulka/downloads/state_retry", short_duration(in + 1), why);
    return aurore::getStr("pulka/downloads/state_failed", why);
}

void open_game(const std::vector<std::string>& ids)
{
    std::vector<const download::Job*> pkgs;
    for (const std::string& job_id : ids)
        if (const download::Job* j = job_of(job_id)) pkgs.push_back(j);
    if (pkgs.empty()) {
        klog::debug("downloads", "game menu: no job left");
        return;
    }
    klog::debug("downloads", "game menu: {} package(s)", pkgs.size());
    if (pkgs.size() == 1) {
        open_job(pkgs[0]->id);
        return;
    }
    using Choice = ui::Choice;
    std::vector<Choice> choices;
    const download_flow::Live live = download_flow::live();
    bool                      active = false, stopped = false;
    for (const download::Job* j : pkgs) {
        active = active || j->state == download::State::Waiting || j->state == download::State::Running;
        stopped = stopped || j->state == download::State::Paused || j->state == download::State::Failed;
    }
    if (active)
        choices.emplace_back("pulka/downloads/pause_game"_i18n, [ids]() {
            klog::info("downloads", "action: pause a game's {} package(s)", ids.size());
            for (const std::string& job_id : ids) download_flow::pause(job_id);
        }, "pause");
    if (stopped)
        choices.emplace_back("pulka/downloads/resume_game"_i18n, [ids]() {
            klog::info("downloads", "action: resume a game's {} package(s)", ids.size());
            for (const std::string& job_id : ids) download_flow::resume(job_id);
        }, "download");
    // Each package, its state at the end; A: its own actions.
    for (const download::Job* j : pkgs) {
        std::string state;
        Choice::Tone tone = Choice::Tone::PLAIN;
        switch (j->state) {
        case download::State::Waiting: state = j->held ? download_flow::held_word(*j) : "pulka/downloads/state_waiting"_i18n; break;
        case download::State::Running:
            state = live.held ? kit_text::str("maintenance/now") : live.total ? std::format("{} %", (int)std::min<uint64_t>(100, live.done * 100 / live.total))
                               : "pulka/downloads/state_starting"_i18n;
            tone = Choice::Tone::ON;
            break;
        case download::State::Paused: state = "pulka/downloads/state_paused"_i18n; tone = Choice::Tone::WARN; break;
        case download::State::Done:
            state = j->place ? "pulka/downloads/state_placed"_i18n : "pulka/downloads/state_done"_i18n;
            tone = Choice::Tone::ON;
            break;
        case download::State::Failed: state = "pulka/downloads/failed_short"_i18n; tone = Choice::Tone::DANGER; break;
        }
        const std::string job_id = j->id;
        choices.emplace_back(j->label.empty() ? j->name : j->label,
                             [job_id]() { open_job(job_id); }, "file", state,
                             "pulka/downloads/group_packages"_i18n, tone);
    }
    const std::string game = pkgs[0]->game.empty() ? pkgs[0]->name : pkgs[0]->game;
    choices.emplace_back("pulka/downloads/remove_game"_i18n, [ids, game]() {
        klog::info("downloads", "action: remove a game's {} package(s)", ids.size());
        ui::confirm_danger(aurore::getStr("pulka/downloads/remove_game_body", game), "pulka/downloads/remove"_i18n,
                           [ids]() {
                               klog::info("downloads", "removal confirmed: {} package(s)", ids.size());
                               for (const std::string& job_id : ids) download_flow::cancel(job_id);
                           });
    }, "trash", "", "", Choice::Tone::DANGER);
    uint64_t size = 0;
    for (const download::Job* j : pkgs) size += j->size;
    safe_sheet::open(game, choices, size ? library_flow::size_text(size) : "");
}

std::string server_name(const download::Job& job)
{
    const auto server = download_flow::server_of(job);
    return server ? server->name : "";
}

static void add_paragraph(std::string& text, const std::string& more)
{
    if (!more.empty()) text += (text.empty() ? "" : "\n\n") + more;
}

void open_job(const std::string& job_id)
{
    const download::Job* j = job_of(job_id);
    if (!j) {
        klog::debug("downloads", "package menu: job gone");
        return;
    }
    klog::debug("downloads", "package menu: state {}, size {}, done {}", (int)j->state, j->size, j->done);
    using Choice = ui::Choice;
    std::vector<Choice> choices;
    switch (j->state) {
    case download::State::Waiting:
    case download::State::Running:
        if (const auto place = download_flow::place_of(*j); place && waiting_line::can_pass(*place))
            choices.emplace_back(kit_text::str("line/pass"), [job_id]() {
                klog::info("downloads", "action: go first");
                download_flow::go_first(job_id);
            }, "bolt", line_text::passes(*place));
        if (const auto server = download_flow::held_by(*j); server && server_sharing_flow::left_alone(*server))
            choices.emplace_back(kit_text::str("terms/see"), [server = *server]() {
                klog::info("downloads", "action: what the server requires");
                server_sharing_flow::held(server, true);
            }, "eye");
        else if (server)
            choices.emplace_back("pulka/downloads/retry"_i18n, [job_id]() {
                klog::info("downloads", "action: ask the server in maintenance again");
                download_flow::try_held(job_id);
            }, "refresh");
        choices.emplace_back("pulka/downloads/pause"_i18n, [job_id]() {
            klog::info("downloads", "action: pause");
            download_flow::pause(job_id);
        }, "pause");
        break;
    case download::State::Paused:
        choices.emplace_back("pulka/downloads/resume"_i18n, [job_id]() {
            klog::info("downloads", "action: resume");
            download_flow::resume(job_id);
        }, "download");
        break;
    case download::State::Failed:
        for (download::Remedy r : download_flow::remedies(*j)) switch (r) {
            case download::Remedy::Retry:
                choices.emplace_back(download_flow::retry_in(*j) >= 0 ? "pulka/downloads/retry_now"_i18n : "pulka/downloads/retry"_i18n,
                                     [job_id]() {
                                         klog::info("downloads", "action: retry");
                                         download_flow::resume(job_id);
                                     }, "refresh");
                break;
            case download::Remedy::OtherAddress:
                choices.emplace_back("pulka/downloads/other_address"_i18n, [job_id]() {
                                         klog::info("downloads", "action: other address");
                                         download_flow::use_other_address(job_id);
                                     },
                                     "globe");
                break;
            case download::Remedy::EditServer:
                choices.emplace_back("pulka/downloads/edit_server"_i18n, [job_id]() {
                    klog::info("downloads", "action: edit the server");
                    const download::Job* job = job_of(job_id);
                    const auto           s = job ? download_flow::server_of(*job) : std::nullopt;
                    if (!s) return;
                    // At another address: the job tried again.
                    server_screen_flow::when_moved(s->id, [job_id]() { download_flow::resume(job_id); });
                    servers_flow::open_server(s->id);
                }, "server");
                break;
            case download::Remedy::FindAgain:
                choices.emplace_back("pulka/downloads/find_again"_i18n, [job_id]() {
                    klog::info("downloads", "action: find again");
                    download_flow::find_again(job_id);
                }, "eye");
                break;
            case download::Remedy::InternalMemory:
                choices.emplace_back("pulka/downloads/internal_memory"_i18n, [job_id]() {
                    klog::info("downloads", "action: install in the internal memory");
                    ui::confirm("pulka/downloads/internal_body"_i18n, "pulka/downloads/internal_go"_i18n,
                                [job_id]() { download_flow::install_internal(job_id); });
                }, "folder");
                break;
            case download::Remedy::InstallAnyway:
                choices.emplace_back("pulka/downloads/install_anyway"_i18n, [job_id]() {
                                         klog::warn("downloads", "action: install anyway, unsigned content accepted");
                                         download_flow::accept_unsigned(job_id);
                                     },
                                     "alert", "", "", Choice::Tone::WARN);
                break;
            }
        break;
    case download::State::Done:
        break;
    }
    if (TimeSpentCard::has(*j))
        choices.emplace_back("pulka/downloads/spent/title"_i18n, [job_id]() {
            klog::info("downloads", "action: where the time goes");
            open_time_spent(job_id);
        }, "history", download_tips::word(*j));
    const bool        done = j->state == download::State::Done;
    const std::string name = j->name;
    choices.emplace_back(done ? "pulka/downloads/forget"_i18n : "pulka/downloads/remove"_i18n,
                         [job_id, name, done]() {
                             klog::info("downloads", "action: {}", done ? "forget" : "remove");
                             if (done) {
                                 download_flow::cancel(job_id);
                                 return;
                             }
                             ui::confirm_danger(aurore::getStr("pulka/downloads/remove_body", name),
                                                "pulka/downloads/remove"_i18n, [job_id]() { download_flow::cancel(job_id); });
                         },
                         "trash", "", "", done ? Choice::Tone::PLAIN : Choice::Tone::DANGER);
    // A failure: what it means; the error itself is in the journal. A maintenance: until when, in its server's words.
    // Its turn waited for: where it stands.
    std::string subtitle;
    if (const auto server = download_flow::held_by(*j); server && server_sharing_flow::left_alone(*server))
        subtitle = server->name + " · " + download_flow::held_text(*j) + "\n\n" + "pulka/downloads/help/terms"_i18n;
    else if (server) {
        const std::string said = maintenance_flow::sentence_and_words(*server);
        subtitle = (said.empty() ? "" : said + "\n\n") + "pulka/downloads/held_help"_i18n;
    }
    if (const auto place = download_flow::place_of(*j)) {
        subtitle = line_text::phrase(*place);
        const std::string server = server_name(*j), passes = line_text::passes(*place);
        if (!server.empty()) subtitle = server + " · " + subtitle;
        if (!passes.empty()) subtitle += "\n" + passes;
        subtitle += "\n\n" + "pulka/downloads/help/queued"_i18n;
    }
    if (j->state == download::State::Failed) {
        const download::Cause c = download::cause_of(j->error, j->unsigned_content);
        subtitle = c == download::Cause::Unsigned ? (j->compressed_content ? "pulka/downloads/rebuilt_note"_i18n
                                                                             : "pulka/downloads/unsigned_note"_i18n)
                 : c == download::Cause::Other    ? j->error
                                                  : aurore::getStr(std::string("pulka/downloads/help/") + download::cause_name(c));
        if (c == download::Cause::NoSpace) subtitle += space_hint(*j);
        // A console nearby may have it: it gives only while Pulka is open there.
        if (c == download::Cause::Away && config::get().take_nearby) subtitle += "\n\n" + "pulka/downloads/help/away_nearby"_i18n;
    }
    else if (j->state != download::State::Done) add_paragraph(subtitle, elsewhere_text(*j));
    add_paragraph(subtitle, served_text(*j));
    safe_sheet::open(name, choices, subtitle);
}

std::string elsewhere_text(const download::Job& job)
{
    using download::Cause;
    if (job.without) return aurore::getStr("pulka/downloads/elsewhere/without", server_name(job));
    if (!job.beside.empty()) return aurore::getStr("pulka/downloads/elsewhere/both", server_name(job), job.beside);
    if (job.left.empty()) return "";
    const auto is = [&job](Cause c) { return job.left_why == download::cause_name(c); };
    const char* key = is(Cause::Maintenance)                       ? "pulka/downloads/elsewhere/maintenance"
                      : is(Cause::Terms)                           ? "pulka/downloads/elsewhere/terms"
                      : is(Cause::Queued)                          ? "pulka/downloads/elsewhere/queued"
                      : is(Cause::Corrupt)                         ? "pulka/downloads/elsewhere/wrong"
                      : is(Cause::Away) || is(Cause::Network) || is(Cause::Server) ? "pulka/downloads/elsewhere/silent"
                                                                   : "pulka/downloads/elsewhere/refused";
    return aurore::getStr(key, job.left, job.taken);
}

std::string elsewhere_line(const download::Job& job)
{
    if (job.without) return aurore::getStr("pulka/downloads/elsewhere/without_line", server_name(job));
    if (!job.beside.empty()) return aurore::getStr("pulka/downloads/elsewhere/both_line", server_name(job), job.beside);
    return job.left.empty() ? "" : aurore::getStr("pulka/downloads/elsewhere/line", job.taken);
}

std::string served_text(const download::Job& job)
{
    // One server alone is worth a word only when its mirrors gave some.
    if (job.served.size() < 2 && std::ranges::none_of(job.served, [](const download::Served& s) { return s.mirrors > 0; })) return "";
    std::string list;
    for (const download::Served& s : job.served) {
        if (!s.bytes) continue;
        const std::string size = library_flow::size_text(s.bytes);
        list += (list.empty() ? "" : ", ") + (s.mirrors ? aurore::getStr("pulka/downloads/elsewhere/mirrors", s.server, size, library_flow::size_text(s.mirrors))
                                                         : std::format("{} ({})", s.server, size));
    }
    klog::debug("downloads", "job {}: given by {} server(s)", job.id, job.served.size());
    return list.empty() ? "" : aurore::getStr("pulka/downloads/elsewhere/served", list);
}

}   // namespace download_actions

// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/critical_section.hpp"
#include "action/compress_flow.hpp"

#include <lz4.h>
#include <lz4hc.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <aurore.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>

#include "action/compress_logic.hpp"
#include "action/installed_flow.hpp"
#include "action/progress_dialog.hpp"
#include "action/rebuilt.hpp"
#include "install/compress_title.hpp"
#include "install/console_core.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/title_id.hpp"

using namespace aurore::literals;

namespace compress_flow
{
namespace
{
using namespace install;
using progress_dialog::mb_text;
using progress_dialog::Progress;

constexpr int LZ4_LEVEL = 6;

std::optional<size_t> lz4_compress(std::span<const uint8_t> in, std::span<uint8_t> out)
{
    const int n = LZ4_compress_HC((const char*)in.data(), (char*)out.data(), (int)in.size(), (int)out.size(), LZ4_LEVEL);
    if (n <= 0) return std::nullopt;
    return (size_t)n;
}

bool lz4_decompress(std::span<const uint8_t> in, std::span<uint8_t> out)
{
    return LZ4_decompress_safe((const char*)in.data(), (char*)out.data(), (int)in.size(), (int)out.size()) == (int)out.size();
}

// The journal on the SD card, written whole through a file beside it (fsync, then rename).
class SdJournal : public JournalStore
{
  public:
    static std::string path() { return paths::data_dir() + "/compress.journal"; }
    std::optional<std::string> load() override
    {
        std::string text;
        if (!paths::read_file(path(), text)) {
            klog::verbose("compress", "journal: none to read");
            return std::nullopt;
        }
        klog::debug("compress", "journal read: {} byte(s)", text.size());
        return text;
    }
    bool save(const std::string& text) override
    {
        const bool ok = paths::atomic_write(path(), text);
        klog::verbose("compress", "journal written: {} byte(s), {}", text.size(), ok ? "ok" : "failed");
        if (!ok) klog::warn("compress", "journal not written ({} byte(s))", text.size());
        return ok;
    }
    void clear() override
    {
        klog::debug("compress", "journal cleared");
        std::remove(path().c_str());
        std::remove((path() + ".tmp").c_str());
        std::remove((path() + ".part").c_str());
    }
};

// What one compression holds between its steps: the console, the keys, the journal and the engine.
struct Session
{
    CoreConsole                      console{CoreStorage_Sd};
    NcaKeys                          keys;
    SdJournal                        journal;
    std::unique_ptr<TitleCompressor> engine;
    std::atomic<bool>                cancel{false};
    std::shared_ptr<Progress>        dialog;   // touched on the UI thread only
    std::atomic<int>                 percent{-1};
    uint64_t                         game = 0;
    std::string                      name;
};

std::string stage_text(CompressStage s)
{
    switch (s) {
        case CompressStage::Measuring: return "pulka/compress/st_measuring"_i18n;
        case CompressStage::Writing: return "pulka/compress/st_writing"_i18n;
        case CompressStage::Checking: return "pulka/compress/st_checking"_i18n;
        case CompressStage::Reading: return "pulka/compress/st_reading"_i18n;
    }
    return "";
}

void log_failed(const std::string& what, const std::string& why)
{
    klog::error("compress", "{} failed: {}", what, why);
    aurore::Logger::warning("compress: {}: {}", what, why);
}

// The user's decision on a compressed game that waits for one.
void decide(const std::string& name, const std::function<void()>& keep, const std::function<void()>& revert)
{
    klog::info("compress", "a compressed game waits for a decision");
    ui::pick(aurore::getStr("pulka/compress/decide", name),
             { "pulka/compress/decide_later"_i18n, "pulka/compress/decide_keep"_i18n, "pulka/compress/decide_revert"_i18n },
             0, [keep, revert](int i) {
                 klog::info("compress", "decision: {}", i == 1 ? "keep" : i == 2 ? "revert" : "later");
                 if (i == 1) keep();
                 else if (i == 2) revert();
             });
}

void keep_session(const std::shared_ptr<Session>& s)
{
    klog::debug("compress", "keep: {:016X}", s->game);
    ui::in_background("compress-keep", [s]() {
        critical_section::Guard critical("compress-keep");   // HOME blocked and the exit held back while this writes
        const Done d = s->engine->keep();
        aurore::sync([s, d]() {
            if (d) {
                klog::info("compress", "{:016X} kept compressed", s->game);
                rebuilt::note({ { s->game, true } });
                ui::info(aurore::getStr("pulka/compress/kept", s->name));
            } else {
                log_failed("keep", d.error());
                ui::error("pulka/compress/keep_failed"_i18n, d.error());
            }
        });
    });
}

void revert_session(const std::shared_ptr<Session>& s)
{
    klog::debug("compress", "revert: {:016X}", s->game);
    ui::in_background("compress-revert", [s]() {
        critical_section::Guard critical("compress-revert");   // HOME blocked and the exit held back while this writes
        const Done d = s->engine->revert();
        aurore::sync([s, d]() {
            if (d) klog::info("compress", "{:016X} reverted", s->game);
            if (d) ui::info(aurore::getStr("pulka/compress/reverted", s->name));
            else {
                log_failed("revert", d.error());
                ui::error("pulka/compress/revert_failed"_i18n, d.error());
            }
        });
    });
}

void after_run(const std::shared_ptr<Session>& s)
{
    klog::info("compress", "{:016X}: compression done", s->game);
    ui::info(aurore::getStr("pulka/compress/done", s->name));
    decide(s->name, [s]() { keep_session(s); }, [s]() { revert_session(s); });
}

void run_session(const std::shared_ptr<Session>& s)
{
    s->cancel = false;
    s->percent = -1;
    klog::info("compress", "{:016X}: compression starts, {} thread(s)", s->game, config::get().compress_threads);
    s->dialog = std::make_shared<Progress>("pulka/compress/compressing"_i18n, s->name, &s->cancel);
    ui::in_background("compress-run", [s]() {
        critical_section::Guard critical("compress-run");   // HOME blocked and the exit held back while this writes
        const aurore::CpuBoostGuard boost(config::get().cpu_boost);   // let go on every way out of the scope
        klog::debug("compress", "cpu boost {}, {} holder(s)", config::get().cpu_boost ? "on" : "off (setting)",
                    aurore::Application::getCpuBoostHolders());
        const auto t_start = std::chrono::steady_clock::now();
        const Done d = s->engine->run();
        klog::debug("compress", "run took {} ms: {}",
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count(),
                    d ? "ok" : d.error());
        aurore::sync([s, d]() {
            const bool cancelled = s->cancel.load();
            if (s->dialog) s->dialog->close();
            s->dialog.reset();
            if (d) after_run(s);
            else if (cancelled) {
                klog::info("compress", "{:016X}: cancelled", s->game);
                ui::notify("pulka/compress/cancelled"_i18n);
            }
            else {
                log_failed("run", d.error());
                ui::error(aurore::getStr("pulka/compress/failed", s->name), d.error() + "pulka/compress/failed_tail"_i18n);
            }
        });
    });
}

void confirm_session(const std::shared_ptr<Session>& s, bool merges)
{
    const CompressReport& r = s->engine->report();
    klog::info("compress", "{:016X}: measured, program {} -> {} byte(s) ({}%), needs {}, free {}, merges update {}",
               s->game,
               r.program_before, r.program_after, r.saving_percent(), r.needed, r.free_space, merges);
    ui::confirm(aurore::getStr("pulka/compress/confirm", s->name, mb_text(r.program_before), mb_text(r.program_after),
                               r.saving_percent(), merges ? "pulka/compress/with_update"_i18n : std::string(), mb_text(r.needed),
                               mb_text(r.free_space)),
                "pulka/compress/go"_i18n, [s]() { run_session(s); });
}

void prepare(const installed_flow::Game& g)
{
    auto s = std::make_shared<Session>();
    s->game = g.game.id;
    s->name = g.name.empty() ? title_id::text(g.game.id) : g.name;
    const bool merges = g.game.update != 0;
    klog::info("compress", "{:016X}: measuring (version {}, update {})", g.game.id, g.game.version, g.game.update);
    s->dialog = std::make_shared<Progress>("pulka/compress/st_measuring"_i18n, s->name, &s->cancel);
    const MetaKey base{ g.game.id, g.game.version, MetaType::Application };
    ui::in_background("compress-prepare", [s, base, merges, update = g.game.update]() {
        const auto  t_start = std::chrono::steady_clock::now();
        std::string why;
        if (ui::quitting()) {
            s->cancel = true;
            why = "cancelled";
        }
        else if (!s->console.ok()) why = s->console.error();
        else if (const auto keys = core_keys(); !keys) why = keys.error();
        else {
            s->keys = *keys;
            CompressOptions options;
            options.threads = (unsigned)config::get().compress_threads;
            klog::debug("compress", "prepare: {} thread(s), merge update {}", options.threads, merges);
            if (merges) options.merge_update = MetaKey{ base.id | 0x800, update, MetaType::Patch };
            CompressCallbacks cb;
            cb.cancel = &s->cancel;
            cb.progress = [s](CompressStage stage, uint64_t done, uint64_t total) {
                // Measuring reads the program twice, minutes for a large game, and writes nothing: it ends at the block
                // it is at once the app quits, as when it is cancelled, since a thread that outlives the app ends it
                // with an error where a forwarder started it (ui::finish_background waits 3 s only). The steps that
                // write are not ended here: they hold the exit back until what they write is whole.
                if (stage == CompressStage::Measuring && ui::quitting() && !s->cancel.exchange(true))
                    klog::info("compress", "{:016X}: measuring left at {} of {} byte(s), the app quits", s->game, done, total);
                const int now = total ? (int)std::min<uint64_t>(100, done * 100 / total) : 0;
                if (now == s->percent.exchange(now)) return;
                klog::verbose("compress", "{} {}% ({} / {} byte(s))", (int)stage, now, done, total);
                aurore::sync([s, stage, done, total]() {
                    if (s->dialog) s->dialog->show(stage_text(stage), done, total);
                });
            };
            s->engine = std::make_unique<TitleCompressor>(s->console, s->keys, s->journal, lz4_compress, lz4_decompress, base, options, cb);
            if (const Done d = s->engine->prepare(); !d) why = d.error();
        }
        klog::debug("compress", "prepare took {} ms: {}",
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count(),
                    why.empty() ? "ok" : why);
        aurore::sync([s, why, merges]() {
            const bool cancelled = s->cancel.load();
            if (s->dialog) s->dialog->close();
            s->dialog.reset();
            if (!why.empty()) {
                if (cancelled) klog::info("compress", "measuring cancelled");
                if (!cancelled) {
                    log_failed("prepare", why);
                    ui::error(aurore::getStr("pulka/compress/cannot", s->name), why);
                }
                return;
            }
            confirm_session(s, merges);
        });
    });
}
}   // namespace

void open()
{
    klog::debug("compress", "open: the list of games");
    if (ui::refuse_read_only()) {
        klog::info("compress", "open refused: read-only mode");
        return;
    }
    const auto games = installed_flow::games();
    std::vector<size_t>      shown;
    std::vector<std::string> labels;
    if (games) {
        for (size_t i = 0; i < games->size(); i++) {
            const installed_flow::Game& g = (*games)[i];
            if (!g.game.base) continue;
            shown.push_back(i);
            labels.push_back((g.name.empty() ? title_id::text(g.game.id) : g.name) + (g.version.empty() ? "" : " · " + g.version) +
                             (g.game.update ? "pulka/compress/plus_update"_i18n : ""));
        }
    }
    klog::debug("compress", "open: {} game(s) can be compressed", shown.size());
    if (shown.empty()) {
        klog::warn("compress", "open: no installed game known");
        ui::error("pulka/compress/title"_i18n, "pulka/compress/none_known"_i18n);
        return;
    }
    const patches::Report& report = ui::patch_report();
    if (const std::string why = compress_logic::signature_blocker(report); !why.empty()) {
        klog::warn("compress", "open: blocked by signature patches: {}", why);
        ui::error("pulka/compress/title"_i18n, why);
        return;
    }
    ui::pick("pulka/compress/which"_i18n, labels, 0, [games, shown](int i) {
        klog::info("compress", "game picked: {} of {}", i + 1, shown.size());
        prepare((*games)[shown[(size_t)i]]);
    });
}

void open_game(uint64_t id)
{
    klog::debug("compress", "open_game {:016X}", id);
    if (ui::refuse_read_only()) {
        klog::info("compress", "open_game refused: read-only mode");
        return;
    }
    const patches::Report& report = ui::patch_report();
    if (const std::string why = compress_logic::signature_blocker(report); !why.empty()) {
        klog::warn("compress", "open_game: blocked by signature patches: {}", why);
        ui::error("pulka/compress/title"_i18n, why);
        return;
    }
    if (const auto games = installed_flow::games()) {
        for (const installed_flow::Game& g : *games) {
            if (g.game.id == id && g.game.base) {
                prepare(g);
                return;
            }
        }
    }
    klog::warn("compress", "open_game: {:016X} is not an installed base game", id);
    ui::error("pulka/compress/title"_i18n, "pulka/compress/none_known"_i18n);
}

void recover_at_start()
{
    if (!paths::exists_or_pending(SdJournal::path())) {
        klog::verbose("compress", "recover: no journal, nothing left");
        return;
    }
    klog::info("compress", "recover: a journal was left, reading it");
    ui::in_background("compress-recover", []() {
        critical_section::Guard critical("compress-recover");   // HOME blocked and the exit held back while this writes
        CoreConsole console(CoreStorage_Sd);
        SdJournal   journal;
        if (!console.ok()) {
            log_failed("recover", console.error());
            return;
        }
        const auto left = TitleCompressor::recover(console, journal);
        klog::debug("compress", "recover: {}", left ? "journal read" : left.error());
        if (!left) {
            log_failed("recover", left.error());
            aurore::sync([why = left.error()]() { ui::error("pulka/compress/left_failed"_i18n, why); });
            return;
        }
        const TitleCompressor::Left found = *left;
        aurore::sync([found]() {
            if (found.found == TitleCompressor::Found::CleanedUp) {
                klog::info("compress", "recover: an unfinished compression undone");
                ui::info("pulka/compress/left_undone"_i18n);
            } else if (found.found == TitleCompressor::Found::AwaitingDecision) {
                const std::string name = title_id::text(found.key.id);
                const uint64_t    id = found.key.id;
                klog::info("compress", "recover: {:016X} waits for a decision", id);
                decide(
                    name,
                    [id, name]() {
                        ui::in_background("compress-keep", [id, name]() {
                            critical_section::Guard critical_inner("compress-keep");   // HOME blocked and the exit held back while this writes
                            CoreConsole sd(CoreStorage_Sd);
                            SdJournal   store;
                            const Done  d = sd.ok() ? TitleCompressor::keep_left(sd, store) : fail(sd.error());
                            aurore::sync([id, name, d]() {
                                if (d) {
                                    rebuilt::note({ { id, true } });
                                    ui::info(aurore::getStr("pulka/compress/kept", name));
                                } else ui::error("pulka/compress/keep_failed"_i18n, d.error());
                            });
                        });
                    },
                    [name]() {
                        ui::in_background("compress-revert", [name]() {
                            critical_section::Guard critical_inner("compress-revert");   // HOME blocked and the exit held back while this writes
                            CoreConsole sd(CoreStorage_Sd);
                            SdJournal   store;
                            const Done  d = sd.ok() ? TitleCompressor::revert_left(sd, store) : fail(sd.error());
                            aurore::sync([name, d]() {
                                if (d) ui::info(aurore::getStr("pulka/compress/reverted", name));
                                else ui::error("pulka/compress/revert_failed"_i18n, d.error());
                            });
                        });
                    });
            }
        });
    });
}

}   // namespace compress_flow

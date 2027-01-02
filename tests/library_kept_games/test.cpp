// library/kept_games: what the console said of its games, kept between two
// starts: a game still made of the same titles found again, one that changed
// asked again; the file written and read back, absent, broken, of a newer
// schema, with members this build does not know.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/kept_games.hpp"

using namespace library;

namespace
{
constexpr uint64_t ASTER = 0x0100000000010000ull, COMET = 0x0100000000020000ull;

InstalledGame aster()
{
    InstalledGame g;
    g.id = ASTER;
    g.base = true;
    g.update = 131072;
    g.dlcs = { ASTER + 0x1001, ASTER + 0x1002 };
    return g;
}

KeptGame kept_of(const InstalledGame& g)
{
    KeptGame k;
    k.made = made_of(g);
    k.name = "The Ballad of Aster";
    k.version = "1.2.0";
    k.size = 14ull << 30;
    k.icon = true;
    return k;
}

// The same titles: the same text. An update, an add-on more, another add-on, no base game: another.
void test_made_of()
{
    const InstalledGame g = aster();
    CHECK(made_of(g) == made_of(aster()));
    InstalledGame updated = g;
    updated.update = 196608;
    CHECK(made_of(updated) != made_of(g));
    InstalledGame more = g;
    more.dlcs.push_back(ASTER + 0x1003);
    CHECK(made_of(more) != made_of(g));
    InstalledGame other = g;
    other.dlcs[1] = ASTER + 0x1009;   // as many add-ons, not the same
    CHECK(made_of(other) != made_of(g));
    InstalledGame card = g;
    card.base = false;
    CHECK(made_of(card) != made_of(g));
    InstalledGame plain;
    plain.id = COMET;
    plain.base = true;
    CHECK(!made_of(plain).empty() && made_of(plain) != made_of(g));
    // Its Switch 2 Edition installed beside it, in place of it, at another version: each another game to read.
    InstalledGame both = g;
    both.first = true;
    both.edition = 0x0400000000010001ull;
    InstalledGame alone = both;
    alone.first = false;
    InstalledGame newer = both;
    newer.edition_version = 65536;
    CHECK(made_of(both) != made_of(g) && made_of(alone) != made_of(both) && made_of(newer) != made_of(both));
}

void test_same()
{
    KeptGames book;
    const InstalledGame g = aster();
    CHECK(book.same(g) == nullptr && book.find(ASTER) == nullptr);
    CHECK(book.put(ASTER, kept_of(g)));
    if (!CHECK(book.same(g) != nullptr)) return;
    CHECK(book.same(g)->name == "The Ballad of Aster" && book.same(g)->size == 14ull << 30);
    // Updated since: what was kept is still there (its name shows meanwhile), but does not hold.
    InstalledGame updated = g;
    updated.update = 196608;
    CHECK(book.same(updated) == nullptr && book.find(ASTER) != nullptr);
    // A game that left the console is forgotten.
    InstalledGame comet;
    comet.id = COMET;
    comet.base = true;
    CHECK(book.put(COMET, kept_of(comet)) && book.size() == 2);
    CHECK(book.ids() == (std::vector<uint64_t>{ ASTER, COMET }));
    CHECK(book.keep_only({ ASTER }) == 1 && book.size() == 1 && book.find(COMET) == nullptr);
    CHECK(book.keep_only({ ASTER }) == 0);
}

void test_written_and_read()
{
    KeptGames book;
    book.language = 3;
    book.put(ASTER, kept_of(aster()));
    KeptGame never;   // no name: the console had none
    never.made = "b0u0d0";
    book.put(COMET, never);
    const std::string text = book.to_json();
    KeptGames back;
    if (!CHECK(back.from_json(text))) return;
    CHECK(back == book && back.language == 3 && back.size() == 2);
    const KeptGame* a = back.find(ASTER);
    if (!CHECK(a != nullptr)) return;
    CHECK(a->icon && !back.find(COMET)->icon);
    CHECK(a->version == "1.2.0" && !back.old_times);
    const KeptGame* c = back.find(COMET);
    CHECK(c && c->name.empty() && c->size == 0);
    CHECK(!KeptGames::newer(text));
}

// The play times an earlier build kept here: dropped, and the file to be written again without them.
void test_old_times()
{
    KeptGames book;
    CHECK(book.from_json("{\"schema\":1,\"language\":2,\"play_upto\":5,\"play_when\":6,\"games\":{"
                         "\"0100000000010000\":{\"made\":\"b0u0d0\",\"play\":7200,\"launches\":3,\"last\":1798000000}}}"));
    CHECK(book.old_times && book.size() == 1);
    const std::string out = book.to_json();
    CHECK(out.find("play") == std::string::npos && out.find("launches") == std::string::npos && out.find("\"last\"") == std::string::npos);
    CHECK(book.from_json(out) && !book.old_times);
}

// Absent, empty, not JSON, not this file: nothing kept, and not "newer".
void test_absent_or_broken()
{
    for (const char* text : { "", "{", "[]", "null", "{\"games\":{}}", "{\"schema\":1}", "{\"schema\":\"1\",\"games\":{}}",
                              "{\"schema\":0,\"games\":{}}", "{\"schema\":1,\"games\":[]}" }) {
        KeptGames book;
        book.put(ASTER, kept_of(aster()));
        CHECK(!book.from_json(text) && book.size() == 0);
        CHECK(!KeptGames::newer(text));
    }
    // Entries that do not hold together are left out, the others read.
    KeptGames book;
    CHECK(book.from_json("{\"schema\":1,\"language\":2,\"games\":{"
                         "\"0100000000010000\":{\"made\":\"b0u0d0\",\"name\":\"Aster\",\"size\":-5,\"play\":\"long\"},"
                         "\"010000000002\":{\"made\":\"b0u0d0\"},"
                         "\"0100000000030000\":{\"name\":\"No made\"},"
                         "\"0100000000040000\":7,"
                         "\"01000000000500zz\":{\"made\":\"b0u0d0\"}}}"));
    CHECK(book.size() == 1 && book.language == 2);
    const KeptGame* a = book.find(ASTER);
    CHECK(a && a->name == "Aster" && a->size == 0);
}

// A newer schema: read as absent, and told apart so that it is never written over.
void test_newer()
{
    const std::string text = "{\"schema\":2,\"language\":2,\"games\":{\"0100000000010000\":{\"made\":\"b0u0d0\",\"name\":\"Aster\"}}}";
    KeptGames book;
    CHECK(!book.from_json(text) && book.size() == 0);
    CHECK(KeptGames::newer(text));
    CHECK(!KeptGames::newer("{\"schema\":1,\"games\":{}}") && !KeptGames::newer("{\"schema\":-3}"));
}

// Members this build does not know, of the file and of a game: passed over, and written back as read.
void test_unknown_members()
{
    const std::string text = "{\"schema\":1,\"language\":2,\"later\":{\"a\":[1,2]},\"games\":{"
                             "\"0100000000010000\":{\"made\":\"b0u0d0\",\"name\":\"Aster\",\"shelf\":\"top\"}}}";
    KeptGames book;
    if (!CHECK(book.from_json(text))) return;
    CHECK(book.size() == 1 && book.find(ASTER)->name == "Aster");
    // The game read again from the console: what was unknown of it stays.
    KeptGame fresh;
    fresh.made = "b0u65536d0";
    fresh.name = "Aster II";
    book.put(ASTER, fresh);
    const std::string out = book.to_json();
    CHECK(out.find("\"later\":{\"a\":[1,2]}") != std::string::npos);
    CHECK(out.find("\"shelf\":\"top\"") != std::string::npos);
    CHECK(out.find("Aster II") != std::string::npos && out.find("\"schema\":1") != std::string::npos);
    KeptGames again;
    CHECK(again.from_json(out) && again.to_json() == out);
}

void test_full()
{
    KeptGames book;
    KeptGame  k;
    k.made = "b0u0d0";
    for (uint64_t i = 0; i < KeptGames::MAX_GAMES; i++) CHECK(book.put(ASTER + (i << 16), k));
    CHECK(!book.put(1, k) && book.size() == KeptGames::MAX_GAMES);
    k.name = "Again";
    CHECK(book.put(ASTER, k) && book.find(ASTER)->name == "Again");   // one already kept is replaced
}
}   // namespace

int main()
{
    test_made_of();
    test_same();
    test_written_and_read();
    test_old_times();
    test_absent_or_broken();
    test_newer();
    test_unknown_members();
    test_full();
    return CHECK_DONE("library kept games: found again while made of the same, written and read back, absent, broken, newer, unknown members");
}

// library/release_dates and library/release_watch: Atlas' dates.json read as
// lantern-bridge reads it (the region of the language, only a day told, day 0
// no day, the schema rule, unknown entries skipped, the eShop's address), and
// which wished games are told as out, once, however many days later.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <cstdio>
#include <string>

#include "check.h"
#include "library/release_dates.hpp"
#include "library/release_watch.hpp"

using namespace library;

namespace
{
constexpr uint64_t GAME = 0x0100000000010000, AMERICAN = 0x0100000000020000, SHOP_ONLY = 0x0100000000030000,
                   VAGUE = 0x0400000000040000, ANNOUNCED = 0x0100000000050000;

void test_dates()
{
    DatesBook book;
    CHECK(book.from_json(R"({"schema":1,"platform":"switch","generated":"2027-01-04","source":"an example","later":1,
        "games":{
          "0100000000010000":{"name":"Amber Isles","qid":"Q900001","later":true,
                              "eshop":{"US":[20270105,"70010000000001"],"GB":[20270106,"70010000000002"],"JP":[20270104,"70010000000003"]}},
          "0100000000020000":{"name":"Brass Comet","eshop":{"US":[20270105,"70010000000004"],"GB":[20270230,"no"]}},
          "0100000000030000":{"name":"Cedar Keep","eshop":{"US":[0,"70010000000005"]}},
          "0400000000040000":{"name":"Dune Signal","expected":[20270401,"quarter"]},
          "0100000000050000":{"name":"Echo Field","expected":[20270501,"day"]},
          "0400000000010001":{"name":"An edition","eshop":{"US":[20270105,"1"]}},
          "Q900002":{"name":"No title id yet","expected":[20270101,"year"]},
          "0100000000060000":{"name":"Nothing said","eshop":"?","expected":[1,"soon"]}
        }})"));
    CHECK(book.size() == 5 && book.generated() == "2027-01-04");
    CHECK(book.name_of(GAME) == "Amber Isles" && book.name_of(0x0100000000090000).empty());
    CHECK(book.release(GAME, "fr")->day == 20270106);
    CHECK(book.release(GAME, "fr")->url == "https://ec.nintendo.com/FR/fr/titles/70010000000002");
    CHECK(book.release(GAME, "ja")->day == 20270104);
    CHECK(book.release(GAME, "ko")->url == "https://ec.nintendo.com/US/en/titles/70010000000001");
    CHECK(book.release(AMERICAN, "de")->day == 20270105);
    CHECK(book.release(AMERICAN, "de")->url == "https://ec.nintendo.com/US/en/titles/70010000000004");
    CHECK(book.release(SHOP_ONLY, "en-US")->day == 0 && !book.release(SHOP_ONLY, "en-US")->url.empty());
    const auto vague = book.release(VAGUE, "en-US");
    CHECK(vague && !vague->day && vague->precision == Precision::Quarter && vague->first == 20270401);
    CHECK(book.release(ANNOUNCED, "en-US")->day == 20270501);
    CHECK(!book.release(0x0100000000060000, "en-US") && !book.release(0x0100000000090000, "en-US"));
    CHECK(eshop_page("pt-BR", "7") == "https://ec.nintendo.com/BR/pt/titles/7");
    CHECK(eshop_page("zh-Hant", "7") == "https://ec.nintendo.com/US/en/titles/7");

    CHECK(!book.from_json(R"({"schema":2,"generated":"2027-01-04","games":{}})"));
    CHECK(book.size() == 0 && !book.release(GAME, "fr"));
    CHECK(!book.from_json("{"));
}

void test_watch()
{
    ReleaseWatch watch;
    // First seen: what is out already is never told.
    CHECK(watch.look({ { GAME, 20270110, false }, { AMERICAN, 20270101, false }, { SHOP_ONLY, 20270105, false }, { VAGUE, 0, false } }, 20270105));
    CHECK(!watch.telling(GAME, 20270105) && !watch.telling(AMERICAN, 20270105) && !watch.telling(SHOP_ONLY, 20270105));
    // Opened days after the release: told then, once.
    CHECK(watch.look({ { GAME, 20270110, false }, { AMERICAN, 20270101, false }, { VAGUE, 0, false } }, 20270114));
    CHECK(watch.telling(GAME, 20270114) == 20270110);
    // The date moves: said already.
    CHECK(!watch.look({ { GAME, 20270120, false }, { AMERICAN, 20270101, false }, { VAGUE, 0, false } }, 20270121));
    CHECK(watch.telling(GAME, 20270121) == 20270110);
    CHECK(watch.telling(GAME, 20270213) == 20270110 && !watch.telling(GAME, 20270214));
    // A day known later, before the game was wished for: never told; after: told.
    CHECK(watch.look({ { VAGUE, 20270102, false } }, 20270122));
    CHECK(!watch.telling(VAGUE, 20270122) && !watch.telling(GAME, 20270122));
    // On the console already: nothing to tell.
    watch.look({ { ANNOUNCED, 20270201, false } }, 20270122);
    watch.look({ { ANNOUNCED, 20270201, true } }, 20270201);
    CHECK(!watch.telling(ANNOUNCED, 20270201));
    // Taken off and wished again: a new wish.
    watch.look({}, 20270202);
    watch.look({ { ANNOUNCED, 20270210, false } }, 20270202);
    watch.look({ { ANNOUNCED, 20270210, false } }, 20270210);
    CHECK(watch.telling(ANNOUNCED, 20270210) == 20270210);
}

void test_file()
{
    ReleaseWatch watch;
    CHECK(watch.from_json(R"({"schema":1,"later":1,"games":{"0100000000010000":{"since":20270101,"out":20270102,"told":20270103,"more":2}}})"));
    CHECK(watch.telling(GAME, 20270104) == 20270102);
    CHECK(watch.to_json().contains("\"later\":1") && watch.to_json().contains("\"more\":2"));
    CHECK(!watch.from_json("") && !watch.telling(GAME, 20270104));
    CHECK(!watch.from_json(R"({"schema":2,"games":{}})"));
    CHECK(ReleaseWatch::newer(R"({"schema":2})") && !ReleaseWatch::newer(R"({"schema":1})") && !ReleaseWatch::newer("x"));
}
}   // namespace

int main()
{
    test_dates();
    test_watch();
    test_file();
    return CHECK_DONE("library_releases");
}

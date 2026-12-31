// source/library/catalog: address resolution, title id kinds, and the text a
// screen shows of a server's.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>

#include "check.h"
#include "library/catalog.hpp"

using namespace library;

namespace
{
void test_resolve()
{
    const std::string base = "https://h.example:8443/a/b/index.json?k=v";
    CHECK(resolve(base, "c.nsp") == "https://h.example:8443/a/b/c.nsp");
    CHECK(resolve(base, "./c.nsp") == "https://h.example:8443/a/b/c.nsp");
    CHECK(resolve(base, "../c.nsp") == "https://h.example:8443/a/c.nsp");
    CHECK(resolve(base, "../../../../c.nsp") == "https://h.example:8443/c.nsp");
    CHECK(resolve(base, "/x/y?z=1") == "https://h.example:8443/x/y?z=1");
    CHECK(resolve(base, "//cdn.example/f") == "https://cdn.example/f");
    CHECK(resolve(base, "HTTPS://Other/f") == "https://Other/f");
    CHECK(resolve(base, "http://other/f") == "");
    CHECK(resolve(base, "ftp://other/f") == "");
    CHECK(resolve(base, "http://h.example:8443/f") == "");   // never back to plain HTTP from https
    // A server of the local network reached in http://: its own files, and https ones.
    const std::string plain = "http://nas.local:8080/lantern/index";
    CHECK(resolve(plain, "c.nsp") == "http://nas.local:8080/lantern/c.nsp");
    CHECK(resolve(plain, "/files/c.nsp") == "http://nas.local:8080/files/c.nsp");
    CHECK(resolve(plain, "http://nas.local:8080/c.nsp") == "http://nas.local:8080/c.nsp");
    CHECK(resolve(plain, "//nas.local:8080/c.nsp") == "http://nas.local:8080/c.nsp");
    CHECK(resolve(plain, "https://cdn.example/f") == "https://cdn.example/f");
    CHECK(resolve(plain, "http://nas.local:80800/c.nsp") == "");
    CHECK(resolve(plain, "http://other.local/c.nsp") == "");
    CHECK(resolve(plain, "//other.local/c.nsp") == "");
    CHECK(resolve("http://", "c.nsp") == "");
    CHECK(resolve(base, "javascript:alert(1)") == "");
    CHECK(resolve("https://h.example", "c") == "https://h.example/c");
    CHECK(resolve("ftp://h.example/", "c") == "");
    CHECK(resolve("https://", "c") == "");
    CHECK(resolve(base, "") == "");
}

void test_titles()
{
    CHECK(kind_of(0x0100AAAA00010000ull) == Kind::Base);
    CHECK(kind_of(0x0100AAAA00010800ull) == Kind::Update);
    CHECK(kind_of(0x0100AAAA00011001ull) == Kind::Dlc);
    CHECK(kind_of(0x0100AAAA00010123ull) == Kind::Unknown);
    CHECK(kind_of(0) == Kind::Unknown);
    // A Switch 2 Edition's program (Annex A.1, L-A.1-6): a base game under the first Switch game, 04 made 01.
    CHECK(is_edition(0x04004D300C5AE001ull) && is_edition(0x04004D300C5AE7FFull));
    CHECK(!is_edition(0x04004D300C5AE000ull) && !is_edition(0x04004D300C5AE800ull) && !is_edition(0x04004D300C5AF001ull));
    CHECK(!is_edition(0x01004D300C5AE001ull) && !is_edition(0));
    CHECK(kind_of(0x04004D300C5AE001ull) == Kind::Base && base_of(0x04004D300C5AE001ull) == 0x01004D300C5AE000ull);
    CHECK(base_of(0x04004D300C5AE7FFull) == 0x01004D300C5AE000ull);
    CHECK(first_edition_of(0x01004D300C5AE000ull) == 0x04004D300C5AE001ull && last_edition_of(0x01004D300C5AE000ull) == 0x04004D300C5AE7FFull);
    // A Switch 2 game of its own, its update and its add-on are what they were.
    CHECK(kind_of(0x04004D300C5AE000ull) == Kind::Base && base_of(0x04004D300C5AE000ull) == 0x04004D300C5AE000ull);
    CHECK(base_of(0x04004D300C5AE800ull) == 0x04004D300C5AE000ull && kind_of(0x04004D300C5AF001ull) == Kind::Dlc);
    CHECK(base_of(0x0100AAAA00010800ull) == 0x0100AAAA00010000ull);
    CHECK(base_of(0x0100AAAA00011001ull) == 0x0100AAAA00010000ull);
    CHECK(base_of(0x0100AAAA00011fffull) == 0x0100AAAA00010000ull);
    // Display text: bounded without cutting a character, controls made spaces.
    CHECK(display_text("a\tb\x7f", 10) == "a b ");
    CHECK(display_text("\xc3\xa9t\xc3\xa9", 4) == "\xc3\xa9t");
    CHECK(display_text("ab\xe2\x82", 10) == "ab\xef\xbf\xbd\xef\xbf\xbd");   // an unfinished sequence replaced
    CHECK(display_text("a\xff\xc0\xaf" "b", 20) == "a\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd" "b");   // invalid, overlong
    // Several lines: their breaks kept (a web form's too), each line as above, the whole at most `max` bytes.
    CHECK(display_lines("one\r\ntwo\tb\n\nthree", 100) == "one\ntwo b\n\nthree");
    CHECK(display_lines("one\ntwo", 5) == "one\nt" && display_lines("one\ntwo", 3) == "one" && display_lines("", 9).empty());
    CHECK(display_text("\xed\xa0\x80", 20) == "\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd");   // a surrogate
}
}   // namespace

int main()
{
    test_resolve();
    test_titles();
    return CHECK_DONE("library: addresses, title ids and shown text passed");
}

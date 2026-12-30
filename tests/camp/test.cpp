// source/homebrew/camp.cpp: the links between Bivouac and this console, and
// the one request it reads, from what a phone sends to what anybody could.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "homebrew/camp.hpp"

namespace
{
const std::string HOME = "https://homebrew.example.org/index/";
const std::string CODE = "k7Qm2xWd-_0123456789abcd";

std::string request(const std::string& target, const std::string& after = " HTTP/1.1\r\nHost: 192.168.1.20:49300\r\n\r\n")
{
    return "GET /" + target + after;
}

void test_link()
{
    const camp::Link link = camp::link_of(HOME, "", "switch", { "tide-clock", "paper-lamp" });
    CHECK(link.url == "https://homebrew.example.org/index/camp/#switch=tide-clock,paper-lamp" && link.carried == 2);
    CHECK(camp::link_of("https://homebrew.example.org", "pt-BR", "switch2", { "a" }).url == "https://homebrew.example.org/pt-br/camp/#switch2=a");

    std::vector<std::string> many;
    for (int i = 0; i < 200; i++) many.push_back("homebrew-" + std::to_string(100 + i));
    const camp::Link cut = camp::link_of(HOME, "fr", "switch", many);
    CHECK(cut.url.size() <= camp::LINK_MOST && cut.url.size() + 13 > camp::LINK_MOST);
    CHECK(cut.carried > 80 && cut.carried < 200 && cut.url.ends_with(many[cut.carried - 1]));
}

void test_waiting()
{
    CHECK(camp::waiting_at(HOME, "fr", "192.168.1.20", 49300, CODE) == "https://homebrew.example.org/index/fr/camp/#to=192.168.1.20:49300/" + CODE);
    // What Bivouac refuses is not shown
    CHECK(camp::waiting_at(HOME, "", "8.8.8.8", 49300, CODE).empty());
    CHECK(camp::waiting_at(HOME, "", "192.168.1.20", 80, CODE).empty());
    CHECK(camp::waiting_at(HOME, "", "192.168.1.20", 49300, "short").empty());
    for (const char* good : { "10.0.0.5", "172.16.0.1", "172.31.255.255", "192.168.0.1" }) CHECK(camp::private_address(good));
    for (const char* bad : { "", "10.0.0", "10.0.0.5.1", "172.15.0.1", "172.32.0.1", "192.169.0.1", "192.168.1.256", "192.168.01.2", "192.168.1.-2", "192.168.1.2 ", "127.0.0.1", "169.254.1.1", "a.b.c.d", "..." })
        CHECK(!camp::private_address(bad));
}

void test_code()
{
    const std::vector<uint8_t> random{ 0, 25, 26, 52, 61, 62, 63, 64, 255 };
    CHECK(camp::code_of(random) == "AZa09-_A_");
    CHECK(camp::is_code(camp::code_of(random)));
    CHECK(!camp::is_code("abcdefg") && !camp::is_code(std::string(65, 'a')) && !camp::is_code("abcd/efgh") && !camp::is_code("abcdéfgh"));
}

void test_read()
{
    auto asked = camp::read(request(CODE + "?switch=jksv,sphaira&ps5=websrv"), CODE, "switch");
    CHECK(asked && asked->ids == std::vector<std::string>({ "jksv", "sphaira" }) && asked->refused == 0);
    asked = camp::read(request(CODE + "?switch=jksv,sphaira&ps5=websrv"), CODE, "switch2");
    CHECK(asked && asked->ids.empty());
    CHECK(camp::read(request(CODE), CODE, "switch") && camp::read(request(CODE + "?"), CODE, "switch"));
    // Each once, the names that are none left out, one console in two parts as Bivouac reads it
    asked = camp::read(request(CODE + "?switch=lamp,lamp,,../x,%3Cb%3E,Torch,-a&switch=kite,lamp&switch"), CODE, "switch");
    CHECK(asked && asked->ids == std::vector<std::string>({ "lamp", "kite" }) && asked->refused == 5);
}

void test_refused()
{
    const auto refused = [](const std::string& text) { return !camp::read(text, CODE, "switch"); };
    CHECK(refused(request("?switch=lamp")) && refused(request("favicon.ico")) && refused(request("")));
    CHECK(refused(request(CODE.substr(1) + "?switch=lamp")) && refused(request(CODE + "x?switch=lamp")) && refused(request(CODE + "/?switch=lamp")));
    CHECK(refused("POST /" + CODE + "?switch=lamp HTTP/1.1\r\n\r\n") && refused("HEAD /" + CODE + "?switch=lamp HTTP/1.1\r\n\r\n"));
    CHECK(refused("GET http://192.168.1.20/" + CODE + "?switch=lamp HTTP/1.1\r\n\r\n"));
    CHECK(refused(request(CODE + "?switch=lamp", "\r\n\r\n")) && refused(request(CODE + "?switch=lamp", " HTTP/2\r\n\r\n")) && refused(request(CODE + "?switch=lamp", " x HTTP/1.1\r\n\r\n")));
    CHECK(refused(request(CODE + "?switch=lamp", " HTTP/1.1")));                    // cut
    CHECK(refused(request(CODE + "?switch=la\tmp")) && refused(request(CODE + "?switch=lampé")) && refused(request(CODE + std::string("?switch=\0lamp", 13))));
    CHECK(!camp::read(request("?switch=lamp"), "", "switch"));                      // no code: nothing is accepted
    // A line of 8 KB is read, a longer one is not
    const std::string open = "GET /" + CODE + "?switch=lamp&ps5=", close = " HTTP/1.1";
    CHECK(!refused(open + std::string(camp::LINE_MOST - open.size() - close.size(), 'a') + close + "\r\n\r\n"));
    CHECK(refused(open + std::string(camp::LINE_MOST - open.size() - close.size() + 1, 'a') + close + "\r\n\r\n"));
}

void test_may_become()
{
    CHECK(camp::may_become("") && camp::may_become("GE") && camp::may_become("GET /abc") && camp::may_become(request(CODE)));
    CHECK(!camp::may_become("\x16\x03\x01") && !camp::may_become("POST /") && !camp::may_become("GET x"));
    CHECK(camp::may_become("GET /" + std::string(camp::LINE_MOST - 5, 'a')) && !camp::may_become("GET /" + std::string(camp::LINE_MOST, 'a')));
    CHECK(!camp::may_become(request(CODE) + std::string(camp::REQUEST_MOST, 'a')));
}

void test_page()
{
    const std::string page = camp::page("fr", "Reçu <b>", "La \"suite\" & fin", { "tide-clock" });
    CHECK(page.starts_with("HTTP/1.1 200 OK\r\n") && page.find("Reçu &lt;b&gt;") != std::string::npos && page.find("La &quot;suite&quot; &amp; fin") != std::string::npos);
    CHECK(page.find("<li>tide-clock</li>") != std::string::npos && page.find("<script") == std::string::npos);
    const size_t body = page.find("\r\n\r\n") + 4;
    CHECK(page.find("Content-Length: " + std::to_string(page.size() - body) + "\r\n") != std::string::npos);
    CHECK(camp::nothing().starts_with("HTTP/1.1 404 ") && camp::nothing().ends_with("\r\n\r\n"));
}
}   // namespace

int main()
{
    test_link();
    test_waiting();
    test_code();
    test_read();
    test_refused();
    test_may_become();
    test_page();
    return CHECK_DONE("camp");
}

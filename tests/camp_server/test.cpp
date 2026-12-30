// source/homebrew/camp_server.cpp over loopback: a phone's request answered
// once, whatever else knocks meanwhile.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <arpa/inet.h>
#include <mutex>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "check.h"
#include "homebrew/camp_server.hpp"

namespace
{
using namespace std::chrono_literals;

const std::string CODE = "k7Qm2xWd-_0123456789abcd";

struct Heard
{
    std::mutex                 lock;
    int                        times = 0;
    std::optional<camp::Asked> asked;

    CampServer::Done fn()
    {
        return [this](const std::optional<camp::Asked>& came) {
            const std::scoped_lock hold(this->lock);
            this->times++;
            this->asked = came;
        };
    }
    int count()
    {
        const std::scoped_lock hold(this->lock);
        return this->times;
    }
    bool wait(std::chrono::milliseconds most = 5s)
    {
        for (const auto until = std::chrono::steady_clock::now() + most; std::chrono::steady_clock::now() < until; std::this_thread::sleep_for(5ms))
            if (this->count()) return true;
        return false;
    }
};

CampServer::Plan plan()
{
    CampServer::Plan out;
    out.code = CODE;
    out.console = "switch";
    out.language = "en";
    out.title = "Camp received";
    out.text = "Go on with it on the console";
    out.none = "Nothing for this console";
    out.lasts = 20s;
    return out;
}

int connected(uint16_t port)
{
    const int   fd = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    to.sin_port = htons(port);
    if (::connect(fd, (sockaddr*)&to, sizeof to) == 0) return fd;
    ::close(fd);
    return -1;
}

std::string rest_of(int fd)
{
    std::string out;
    char        buffer[4096];
    for (ssize_t n; (n = ::recv(fd, buffer, sizeof buffer, 0)) > 0;) out.append(buffer, (size_t)n);
    ::close(fd);
    return out;
}

void say(int fd, const std::string& text)
{
    CHECK(::send(fd, text.data(), text.size(), MSG_NOSIGNAL) == (ssize_t)text.size());
}

std::string ask(uint16_t port, const std::string& text)
{
    const int fd = connected(port);
    CHECK(fd >= 0);
    say(fd, text);
    return rest_of(fd);
}

void test_once()
{
    Heard       heard;
    CampServer  server;
    std::string why;
    CHECK(server.start(plan(), heard.fn(), &why) && server.port() >= 1024);
    // What is not the phone: refused, and it still waits
    const std::string refused = ask(server.port(), "GET /favicon.ico HTTP/1.1\r\n\r\n");
    CHECK(refused == camp::nothing());
    CHECK(ask(server.port(), "GET /k7Qm2xWd?switch=lamp HTTP/1.1\r\n\r\n") == refused);
    CHECK(ask(server.port(), "\x16\x03\x01\x02").empty());
    CHECK(heard.count() == 0);
    // A connection that says nothing holds nobody back, and a request may come in pieces
    const int silent = connected(server.port()), phone = connected(server.port());
    say(phone, "GET /" + CODE + "?switch=jksv,sphai");
    std::this_thread::sleep_for(120ms);
    say(phone, "ra&ps5=websrv HTTP/1.1\r\nHost: 192.168.1.20\r\n\r\n");
    const std::string page = rest_of(phone);
    CHECK(page.starts_with("HTTP/1.1 200 ") && page.find("Go on with it on the console") != std::string::npos && page.find("<li>sphaira</li>") != std::string::npos);
    CHECK(heard.wait() && heard.asked && heard.asked->ids == std::vector<std::string>({ "jksv", "sphaira" }));
    ::close(silent);
    // The code was for one camp: nobody is there any more
    CHECK(connected(server.port()) < 0);
    server.stop();
    CHECK(heard.count() == 1);
}

void test_nothing_for_this_console()
{
    Heard       heard;
    CampServer  server;
    std::string why;
    CHECK(server.start(plan(), heard.fn(), &why));
    CHECK(ask(server.port(), "GET /" + CODE + "?ps5=websrv HTTP/1.1\r\n\r\n").find("Nothing for this console") != std::string::npos);
    CHECK(heard.wait() && heard.asked && heard.asked->ids.empty());
}

void test_its_time()
{
    Heard            heard;
    CampServer       server;
    std::string      why;
    CampServer::Plan brief = plan();
    brief.lasts = 200ms;
    CHECK(server.start(brief, heard.fn(), &why));
    CHECK(heard.wait() && !heard.asked);
    CHECK(connected(server.port()) < 0);
}

void test_a_slow_one_is_let_go()
{
    Heard            heard;
    CampServer       server;
    std::string      why;
    CampServer::Plan hurried = plan();
    hurried.patience = 150ms;
    CHECK(server.start(hurried, heard.fn(), &why));
    std::vector<int> slow;
    for (size_t i = 0; i < CampServer::CLIENTS; i++) {
        slow.push_back(connected(server.port()));
        say(slow.back(), "GET /k");
    }
    // Every place is taken: the phone has one as soon as they are let go
    CHECK(ask(server.port(), "GET /" + CODE + "?switch=lamp HTTP/1.1\r\n\r\n").starts_with("HTTP/1.1 200 "));
    CHECK(heard.wait() && heard.asked);
    for (const int fd : slow) CHECK(rest_of(fd).empty());
}

void test_left()
{
    Heard       heard;
    std::string why;
    uint16_t    port = 0;
    {
        CampServer server;
        CHECK(server.start(plan(), heard.fn(), &why));
        port = server.port();
        server.stop();
        CHECK(connected(port) < 0);
        CHECK(server.start(plan(), heard.fn(), &why));   // a new code
        port = server.port();
    }
    CHECK(connected(port) < 0 && heard.count() == 0);
}
}   // namespace

int main()
{
    test_once();
    test_nothing_for_this_console();
    test_its_time();
    test_a_slow_one_is_let_go();
    test_left();
    return CHECK_DONE("camp_server");
}

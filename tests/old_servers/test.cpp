// What a Pulka from before the kit's sign-in left on the SD card, read by the
// kit: the servers it had, still signed in with the same token and keys. The
// two files are the very bytes that Pulka wrote (its library/servers and
// lantern_app/credential_store), sealed for the console whose key is KEY; the
// server, the token and the keys are made up. Then schema 1, from before
// Lantern, carried over once (library/old_servers). Both then go to the list
// every Boréale app shares (lantern_kit/shared_servers), still signed in.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>

#include "check.h"
#include "fs.hpp"
#include "lantern_kit/credential_store.hpp"
#include "lantern_kit/servers.hpp"
#include "lantern_kit/shared_servers.hpp"
#include "library/old_servers.hpp"
#include "temp_dir.hpp"
#include "util/paths.hpp"

using namespace lantern_kit;

namespace
{
// Pulka's own list, before it was shared.
std::string own_list() { return paths::data_dir() + "/servers.json"; }

constexpr unsigned char KEY[16] = { 47, 7, 169, 11, 197, 46, 64, 154, 24, 123, 69, 64, 223, 232, 3, 185 };

const std::string SERVERS = R"({
  "device": "Pulka 7KQX",
  "schema": 2,
  "servers": [
    {
      "asked": [
        "library",
        "saves",
        "account"
      ],
      "connection": "lan",
      "id": "0123456789abcdef",
      "lan_url": "https://192.168.1.5:8443",
      "name": "Living room",
      "uid": "6f1c2a8e-4b7d-4e2a-9c31-8d5e2f0a7b14",
      "wan_url": "https://shelf.example.org"
    },
    {
      "connection": "auto",
      "id": "fedcba9876543210",
      "lan_url": "",
      "name": "Den",
      "uid": "",
      "wan_url": "https://den.example.org"
    }
  ]
}
)";

const std::string CREDENTIALS = R"({
  "schema": 1,
  "servers": {
    "6f1c2a8e-4b7d-4e2a-9c31-8d5e2f0a7b14": {
      "key": "v1:U91L5dEpi+nLIVlhDajQIR4frPX381aWjE5wsmG3XUAl8lDNZHu3EAEveU4/I/KL4FbfkBzeB6eYceSsX5YeKQYkUhi2rastg0o9Phn4KuS2GCh+GrAG2rH4ZhiqLDjYTOGj2xYDJCy1fZGW1dSqqQ==",
      "spki": "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0efeeedecebeae9e8e7e6e5e4e3e2e1e0",
      "token": "v1:B+R908RslExE6eB8RalnGJ5R5zowyGzH7wXGjRT+Bu6hBVRuhZkzTSmPgD6Ww+nsFbogKLjyHR0iio87eoiZ"
    }
  }
}
)";

// The SD card as that Pulka left it.
struct OldCard : TempDir
{
    OldCard() : TempDir("old_servers", TempDir::Enter)
    {
        CHECK(paths::ensure_dir(paths::data_dir()));
        fs::write(paths::data_dir() + "/device.key", std::string(reinterpret_cast<const char*>(KEY), sizeof KEY));
        fs::write(paths::data_dir() + "/servers.json", SERVERS);
        fs::write(paths::data_dir() + "/lantern.json", CREDENTIALS);
    }
};

void check_signed_in(const Server& s)
{
    FileCredentialStore store(credentials_file());
    const auto          kept = store.load(s.uid, {});
    if (!CHECK(kept && *kept)) return;
    CHECK((*kept)->token == "tok-fictional-1");
    if (CHECK((*kept)->key.has_value())) CHECK((*(*kept)->key)[0] == 1 && (*(*kept)->key)[31] == (uint8_t)(31 * 7 + 1));
    if (CHECK((*kept)->spki.has_value())) CHECK((*(*kept)->spki)[0] == 255 && (*(*kept)->spki)[31] == 224);
}

void test_still_signed_in()
{
    OldCard card;
    CHECK(!library::carry_old_servers(own_list()));   // nothing to carry over
    CHECK(fs::read(own_list()) == SERVERS);
    const Shared shared = share_servers();
    CHECK(shared.renamed.empty() && shared.replaced.empty());
    CHECK(!paths::exists_or_pending(own_list()) && !paths::exists_or_pending(paths::data_dir() + "/lantern.json"));

    auto servers = load_servers();
    if (!CHECK(servers.size() == 2)) return;
    const Server& a = servers[0];
    CHECK(a.id == "0123456789abcdef" && a.name == "Living room" && a.connection == Connection::Lan);
    CHECK(a.lan_url == "https://192.168.1.5:8443" && a.wan_url == "https://shelf.example.org");
    CHECK(a.uid == "6f1c2a8e-4b7d-4e2a-9c31-8d5e2f0a7b14" && a.kept.empty());
    CHECK(a.asked == std::vector<std::string>({ "library", "saves", "account" }));
    CHECK(servers[1].id == "fedcba9876543210" && servers[1].uid.empty());   // never signed in to
    CHECK(load_device_name() == "Pulka 7KQX");
    check_signed_in(a);

    // The list saved again (a server renamed): signed in all the same.
    servers[0].name = "Attic";
    std::string why;
    CHECK(save_servers(servers, &why));
    const auto again = load_servers();
    CHECK(again.size() == 2 && again[0].name == "Attic" && load_device_name() == "Pulka 7KQX");
    if (!again.empty()) check_signed_in(again[0]);
}

// The list every app shares, as the kit's screen of the servers reads it: nothing to carry over, and nothing
// lost by looking at it again, saving it as it is, or moving a server.
void test_shared_list_kept()
{
    OldCard card;
    (void)share_servers();
    const std::string file = paths::sd_root() + "/config/boreale/servers.json";
    const std::string before = fs::read(file);
    const Shared      again = share_servers();
    CHECK(again.renamed.empty() && again.replaced.empty() && fs::read(file) == before);
    std::string why;
    CHECK(save_servers(load_servers(), &why) && fs::read(file) == before);

    auto servers = load_servers();
    if (!CHECK(servers.size() == 2)) return;
    CHECK(move_server(servers, "fedcba9876543210", 0) && save_servers(servers, &why));
    const auto moved = load_servers();
    if (!CHECK(moved.size() == 2)) return;
    CHECK(moved[0].id == "fedcba9876543210" && moved[1].uid == "6f1c2a8e-4b7d-4e2a-9c31-8d5e2f0a7b14");
    check_signed_in(moved[1]);   // the account stays linked
}

// Another console's card: the servers stay, the token cannot be opened.
void test_other_console()
{
    OldCard card;
    fs::write(paths::data_dir() + "/device.key", std::string(16, 'x'));
    (void)share_servers();
    FileCredentialStore store(credentials_file());
    const auto          kept = store.load("6f1c2a8e-4b7d-4e2a-9c31-8d5e2f0a7b14", {});
    CHECK(load_servers().size() == 2 && kept && !*kept);
}

void test_schema_1()
{
    TempDir card("old_servers_1", TempDir::Enter);
    CHECK(!library::carry_old_servers(own_list()));   // no file
    CHECK(paths::ensure_dir(paths::data_dir()));

    // With what it held for the other protocols: carried over once, without it.
    const std::string server = R"({"id":"b2","name":"Den","wan_url":"https://den.example.org")";
    const std::string old = R"({"schema":1,"mirror":{"on":true},"servers":[)" + server +
                            R"(,"format":"api","username":"kid","password":"v1:sealed","pin":"sha256//abc","shelf":"top"}]})";
    fs::write(own_list(), old);
    CHECK(library::carry_old_servers(own_list()));
    const std::string carried = fs::read(own_list());
    (void)share_servers();
    auto list = load_servers();
    if (!CHECK(list.size() == 1)) return;
    CHECK(list[0].name == "Den" && list[0].uid.empty());   // it signs in again
    const std::string& text = carried;
    for (const char* gone : { "username", "password", "sealed", "sha256//abc", "\"format\"", "\"pin\"" })
        CHECK(text.find(gone) == std::string::npos);
    CHECK(text.find("\"schema\": 2") != std::string::npos && text.find("\"shelf\": \"top\"") != std::string::npos &&
          text.find("\"mirror\"") != std::string::npos);
    CHECK(!library::carry_old_servers(own_list()));

    // No schema at all, the oldest ones: the same.
    CHECK(!library::old_servers_carried(R"({"servers":[)" + server + "}]}").empty());

    // A newer file, or one that is not a list of servers: as it was.
    for (const std::string& other : { R"({"schema":3,"servers":[)" + server + "}]}", std::string(R"({"schema":1})"), std::string("not json") }) {
        fs::write(own_list(), other);
        CHECK(!library::carry_old_servers(own_list()) && fs::read(own_list()) == other);
    }
}
}   // namespace

int main()
{
    test_still_signed_in();
    test_shared_list_kept();
    test_other_console();
    test_schema_1();
    return CHECK_DONE("old servers: an earlier Pulka's servers and tokens kept, another console's not opened, schema 1 carried over once passed");
}

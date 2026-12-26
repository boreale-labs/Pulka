// lantern_app/file_chunks — a file's chunks and where they are read, for whoever reads it (range_source, package): the
// index its server lists (SPEC.md § 22.1), by which each chunk is checked before it is used, and the mirrors that
// server names (§ 19.7). Several servers may have the same file: one index checks them all, whoever gave it, so that
// one without an index is checked too (§ 22.6). Two that list the same cut with other hashes are never put together,
// and an index that two of them do not match is not believed any more.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>

#include <lantern/lantern.hpp>

#include "lantern_app/without_server.hpp"
#include "library/catalog.hpp"

namespace lantern_app
{

// One file's index, kept as the file goes from server to server. Any thread.
class SharedIndex
{
  public:
    struct Found
    {
        std::unique_ptr<lantern::FileSources> file;           // null: nothing to check it by, read as it comes
        bool                                  mixes = true;   // its bytes may follow those another server gave
    };
    // What there is of the file at `target` on the server `uid`: its list of chunks, that `chunks` says where to read
    // (nothing for none), or the one had already, and a grant for its mirrors. Asked over `client`, signed in, which blocks.
    Found find(lantern::Client& client, const std::string& uid, const lantern::DownloadTarget& target,
               const std::optional<library::ChunkList>& chunks);
    // The same while that server is away (lantern_app/without_server): the list is had from whoever has it, and checked by
    // what the catalogue says of it. `client` made no handshake. Null: the server answers, or nobody has the file.
    struct FoundAway
    {
        std::unique_ptr<AwayFile> file;
        bool                      mixes = true;
        bool                      answers = false;   // the server does
    };
    FoundAway find_away(lantern::Client& client, const std::string& uid, const lantern::DownloadTarget& target,
                        const std::optional<library::ChunkList>& chunks, const Permit& permit);
    // For a server read beside another one, whose bytes go in the same contents: the file with the list had already, and no
    // mirror. Null when there is none, or when this server lists something else or did not match it: it is not to be mixed.
    std::unique_ptr<lantern::FileSources> beside(const std::string& uid, const lantern::DownloadTarget& target,
                                                 const std::optional<library::ChunkList>& chunks);
    // The list had, nothing when no server gave one that could be used.
    std::optional<lantern::ChunkIndex> had();
    // The server `uid` gave a chunk that does not match. True when it is the index that is in doubt now, another server
    // having failed by it too: the file is then to be found again, whole from one of them (Found::mixes).
    bool wrong(const std::string& uid);

  private:
    // Whether `its`, listed by a server as `sha256`, goes with the one had already: kept when it is the first. Under `lock`.
    bool agrees(const lantern::ChunkIndex& its, const std::string& sha256);

    std::mutex                         lock;
    std::optional<lantern::ChunkIndex> index;
    std::string                        listed;   // the index's own SHA-256
    std::set<std::string>              failed;   // the servers that did not match it
    bool                               doubted = false;
};

// What this console learnt of a server's mirrors, for as long as Pulka runs, told to nobody.
lantern::SourceMemory& mirror_memory(const std::string& uid);

}   // namespace lantern_app

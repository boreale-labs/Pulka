// An NSZ or XCZ placed as the NSP or XCI it was, for a launcher that does not
// read the compressed form: the file is fetched and checked as any placed
// package, and stays in its `.part` files (place_nup, `staged`); here it is
// made over on the card (install/unpack.hpp, no key asked), into the result's
// own `.part` files, which are read back and then named. The downloaded file
// is deleted (by the caller, once placed.json lists the result) only once the
// result is in place: a conversion cut short starts again from it. In parts when the card is FAT32, as anything placed.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "lantern_app/nup_place.hpp"

namespace lantern_app
{

// `staged`: the downloaded file's plan. `what`: the package as the result is
// placed (its format "nsp" or "xci"; `size` is set here). `ours`: the files of
// placed.json, in lower case. `progress`: the result's bytes, written then
// read back. `free_space`: the card's free bytes (nothing: not asked).
// On a stop or a failure the downloaded file is kept and the result's parts
// are deleted.
PlaceResult convert_placed(const std::vector<PlaceFile>& staged, Placement what, const std::string& sd_root,
                           const std::set<std::string>& ours, const std::atomic<bool>* stop,
                           const std::function<void(uint64_t done, uint64_t total)>& progress,
                           const std::function<uint64_t()>& free_space = {});

// Deletes what a conversion of `what` left unfinished (its size not known): the `.part` files of the result, in either form.
void drop_converted(Placement what, const std::string& sd_root);

}   // namespace lantern_app

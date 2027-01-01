// libFuzzer target: source/install/unpack.cpp on any bytes, an NSZ or an XCZ
// from a server. Beyond the sanitizers: what is written is never more than the
// size planned, and a result that finishes is exactly that size.
#include "fuzz.h"
#include "install/unpack.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    using namespace install;
    MemorySource src(std::vector<uint8_t>(data, data + size), 4096);
    const auto   plan = unpack_plan(src);
    if (!plan || plan->size > (64u << 20)) return 0;
    uint64_t   written = 0;
    const Done done = unpack_write(*plan, src, [&](const uint8_t*, size_t n) {
        written += n;
        FUZZ_ASSERT(written <= plan->size);
        return true;
    });
    if (done) FUZZ_ASSERT(written == plan->size);
    return 0;
}

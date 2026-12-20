#pragma once
#include <atomic>
#include <cstdint>
#include <string>

namespace FullDex3ds {
struct PrepareRequest {
    std::string romPath;
    std::string newDirectory; // Parent exists; this directory must not exist.
    uint64_t titleId = 0;
    uint32_t interfaceHash = 0; // Must match the runtime that will load code.nxm.
    int threads = 1;
    std::atomic<int>* progress = nullptr;
};

// Synchronous, in-process preparation. A failure can leave a partial new
// directory; it never deletes an existing directory, ROM, or save.
bool PrepareCartridge(const PrepareRequest& request, std::string& error);
}

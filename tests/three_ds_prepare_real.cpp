// Manual private-data test: argv[1] is the ROM, argv[2] a new directory.
#include "../frontend/three_ds_prepare.h"
#include <atomic>
#include <cstdio>
#include <string>

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    std::atomic<int> progress{0};
    FullDex3ds::PrepareRequest r;
    r.romPath = argv[1]; r.newDirectory = argv[2]; r.titleId = 0x0004000000055e00ull;
    r.interfaceHash = 0x12345678; // Test-only ABI, not usable by a game runtime.
    r.threads = 3; r.progress = &progress;
    std::string error;
    if (!FullDex3ds::PrepareCartridge(r, error)) {
        std::fprintf(stderr, "preparation failed: %s\n", error.c_str()); return 1;
    }
    if (progress != 100 || FullDex3ds::PrepareCartridge(r, error)) return 3;
    std::puts("Prepared successfully; an existing directory was protected.");
}

// Manual, local-only end-to-end preparation test. The generated module is private.
#include "../frontend/three_ds_translate.h"
#include <atomic>
#include <cstdio>
#include <string>

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    FullDex3ds::CartridgeData data;
    std::string error;
    if (!FullDex3ds::ReadPlainCartridge(argv[1], 0x0004000000055e00ull, data, error)) {
        std::fprintf(stderr, "prepare: %s\n", error.c_str()); return 1;
    }
    std::atomic<int> progress{0};
    FullDex3ds::TranslationRequest r;
    r.outputPath = argv[2]; r.romfsPath = argv[1]; r.romfsOffset = data.romfsOffset;
    r.interfaceHash = 0x12345678; // Test only; not compatible with an actual runtime.
    r.threads = 3; r.progress = &progress;
    if (!FullDex3ds::TranslateCartridge(r, data, error)) {
        std::fprintf(stderr, "translation: %s\n", error.c_str()); return 1;
    }
    std::printf("Cartridge translation completed: %d%%\n", progress.load());
}

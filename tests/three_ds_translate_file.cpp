// Manual local integration test. Inputs and output are private game-derived data.
#include "../frontend/three_ds_translate.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>

int main(int argc, char** argv)
{
    if (argc != 6) {
        std::fprintf(stderr, "usage: %s code.bin exheader.bin romfs.bin output.nxm interface-hash\n", argv[0]);
        return 2;
    }
    FullDex3ds::TranslationRequest r;
    r.codePath = argv[1]; r.exheaderPath = argv[2]; r.romfsPath = argv[3]; r.outputPath = argv[4];
    char* end = nullptr;
    const unsigned long hash = std::strtoul(argv[5], &end, 0);
    if (!end || *end || !hash || hash > 0xfffffffful) return 2;
    r.interfaceHash = static_cast<uint32_t>(hash);
    r.threads = 3;
    std::atomic<int> progress{0};
    r.progress = &progress;
    std::string error;
    if (!FullDex3ds::TranslatePrepared(r, error)) {
        std::fprintf(stderr, "translation failed at %d%%: %s\n", progress.load(), error.c_str());
        return 1;
    }
    std::printf("translation complete: %d%%\n", progress.load());
}

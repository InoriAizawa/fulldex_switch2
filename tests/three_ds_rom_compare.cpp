// Local comparison against previously prepared files; no game data is included.
#include "../frontend/three_ds_rom.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

static std::vector<uint8_t> Read(const char* p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}
int main(int argc, char** argv) {
    if (argc != 5) return 2;
    FullDex3ds::CartridgeData result;
    std::string error;
    if (FullDex3ds::ReadPlainCartridge(argv[1], 1, result, error)) return 3;
    if (!FullDex3ds::ReadPlainCartridge(argv[1], 0x0004000000055e00ull, result, error)) {
        std::fprintf(stderr, "%s\n", error.c_str()); return 4;
    }
    if (result.code != Read(argv[2]) || result.exheader != Read(argv[3])) {
        std::fprintf(stderr, "Prepared code or exheader differs\n"); return 5;
    }
    std::ifstream image(argv[1], std::ios::binary), extracted(argv[4], std::ios::binary | std::ios::ate);
    if (!image || !extracted || static_cast<uint64_t>(extracted.tellg()) != result.romfsSize) return 6;
    extracted.seekg(0);
    image.seekg(result.romfsOffset);
    std::vector<char> a(65536), b(65536);
    for (uint64_t remaining = result.romfsSize; remaining;) {
        size_t n = static_cast<size_t>(std::min<uint64_t>(remaining, a.size()));
        if (!image.read(a.data(), n) || !extracted.read(b.data(), n) || !std::equal(a.begin(), a.begin() + n, b.begin()))
            return 7;
        remaining -= n;
    }
    std::puts("Code, exheader and entire RomFS match the prepared data.");
}

#include "../frontend/three_ds_translate.h"
#include "../third_party/fulldex-3ds/port/switch/game_module.h"

#include <atomic>
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

int main(int argc, char** argv)
{
    assert(argc == 2);
    const std::filesystem::path root(argv[1]);
    std::filesystem::create_directories(root);
    const auto codePath = root / "code.bin";
    const auto headerPath = root / "exheader.bin";
    const auto output = root / "test.nxm";
    assert(!std::filesystem::exists(output));
    // Synthetic ARM function: bx lr. No proprietary game data.
    std::vector<unsigned char> code(4096);
    code[0] = 0x1e; code[1] = 0xff; code[2] = 0x2f; code[3] = 0xe1;
    std::vector<unsigned char> header(0x40);
    auto word = [&](int at, uint32_t value) {
        for (int i = 0; i != 4; ++i) header[at + i] = (value >> (i * 8)) & 0xff;
    };
    word(0x10, 0x100000); word(0x14, 1); word(0x18, 4);
    word(0x20, 0x101000); word(0x30, 0x102000);
    { std::ofstream f(codePath, std::ios::binary); f.write((char*)code.data(), code.size()); }
    { std::ofstream f(headerPath, std::ios::binary); f.write((char*)header.data(), header.size()); }

    std::atomic<int> progress{0};
    FullDex3ds::TranslationRequest r;
    r.codePath = codePath.string(); r.exheaderPath = headerPath.string();
    r.outputPath = output.string(); r.progress = &progress;
    std::string error;
    assert(!FullDex3ds::TranslatePrepared(r, error)); // Runtime identity is required.
    r.interfaceHash = 0x12345678; // Test value only: not a real runtime ABI.
    assert(FullDex3ds::TranslatePrepared(r, error));
    assert(progress == 100);
    game_module::Header module{};
    { std::ifstream f(output, std::ios::binary); f.read((char*)&module, sizeof module); assert(f); }
    assert(module.interface_hash == r.interfaceHash);
    assert(!FullDex3ds::TranslatePrepared(r, error)); // Never overwrite the first output.
    assert(error == "Output already exists or cannot be checked");
    r.outputPath = (root / "other.nxm").string();
    { std::ofstream f(r.outputPath + ".tmp"); f << "preserve"; }
    assert(!FullDex3ds::TranslatePrepared(r, error));
    assert(error == "Temporary output already exists or cannot be checked");
}

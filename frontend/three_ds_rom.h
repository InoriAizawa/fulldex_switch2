#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace FullDex3ds {
// Read-only preparation of a plain cartridge image. The RomFS remains in the
// original image; this is not an install and does not make the ROM disposable.
struct CartridgeData {
    uint64_t titleId = 0;
    std::string sourcePath;
    std::vector<uint8_t> code;
    std::vector<uint8_t> exheader;
    uint64_t romfsOffset = 0;
    uint64_t romfsSize = 0;
};
bool ReadPlainCartridge(const std::string& path, uint64_t expectedTitle,
                        CartridgeData& result, std::string& error);
}

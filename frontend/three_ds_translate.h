#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include "three_ds_rom.h"

namespace FullDex3ds {

// Initial in-process adapter for already prepared data, not a ROM reader.
// The interface hash must come from the exact runtime that will load the module.
struct TranslationRequest {
    std::string codePath;
    std::string exheaderPath;
    std::string outputPath;
    std::string romfsPath;
    uint64_t romfsOffset = 0;
    uint32_t interfaceHash = 0;
    int threads = 1;
    std::atomic<int>* progress = nullptr;
};

// Never overwrites an existing output. The caller owns paths and progress for
// the duration of this synchronous call and must serialize calls per output.
bool TranslatePrepared(const TranslationRequest& request, std::string& error);

// The caller supplies data read from a plain cartridge and keeps that ROM
// present; romfsPath and romfsOffset identify its level-3 RomFS.
bool TranslateCartridge(const TranslationRequest& request, const CartridgeData& data, std::string& error);

}

#include "three_ds_rom.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <sys/stat.h>

namespace FullDex3ds {
namespace {
struct Close { void operator()(FILE* f) const { if (f) fclose(f); } };
using File = std::unique_ptr<FILE, Close>;
uint32_t U32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
uint64_t U64(const uint8_t* p) { return U32(p) | uint64_t(U32(p + 4)) << 32; }
bool Range(uint64_t at, uint64_t size, uint64_t total) { return at <= total && size <= total - at; }
bool ReadAt(FILE* f, uint64_t at, void* dst, size_t size, uint64_t total) {
    return Range(at, size, total) && at <= uint64_t(INT64_MAX) &&
           fseeko(f, static_cast<off_t>(at), SEEK_SET) == 0 && fread(dst, 1, size, f) == size;
}

// Backward LZ77 decoder adapted from Toronja Loader v0.2.1,
// port/direct/dump.cpp, EUPL-1.2; bounds checked for malformed input.
bool Unpack(const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
    if (in.size() < 8) return false;
    const uint32_t ends = U32(&in[in.size() - 8]), grows = U32(&in[in.size() - 4]);
    const size_t tail = ends >> 24, packed = ends & 0xffffff;
    if (tail > packed || packed > in.size() || grows > (64u << 20)) return false;
    out.assign(in.size() + grows, 0);
    std::copy(in.begin(), in.end(), out.begin());
    size_t i = in.size() - tail, o = out.size();
    const size_t stop = in.size() - packed;
    while (i > stop) {
        uint32_t bits = out[--i];
        for (int k = 0; k < 8 && i > stop && o; k++, bits <<= 1) {
            if (!(bits & 0x80)) { out[--o] = out[--i]; continue; }
            if (i < stop + 2) return false;
            i -= 2;
            const uint32_t v = out[i] | uint32_t(out[i + 1]) << 8;
            const size_t n = (v >> 12) + 3, back = (v & 0xfff) + 3;
            if (n > o || o - 1 + back >= out.size()) return false;
            for (size_t j = 0; j < n; j++) { --o; out[o] = out[o + back]; }
        }
    }
    return true;
}
}

bool ReadPlainCartridge(const std::string& path, uint64_t expectedTitle,
                        CartridgeData& result, std::string& error) {
    result = {}; error.clear();
    struct stat st;
    File f(fopen(path.c_str(), "rb"));
    if (!f || stat(path.c_str(), &st) || st.st_size < 0)
        return error = "Cannot open the 3DS file", false;
    const uint64_t total = static_cast<uint64_t>(st.st_size), unit = 512;
    uint8_t card[512], ncch[512], exefs[512], ivfc[0x60];
    if (!ReadAt(f.get(), 0, card, sizeof card, total) || memcmp(card + 0x100, "NCSD", 4))
        return error = "Not a 3DS cartridge image", false;
    const uint64_t part = uint64_t(U32(card + 0x120)) * unit;
    const uint64_t partSize = uint64_t(U32(card + 0x124)) * unit;
    if (!part || !Range(part, partSize, total) || partSize < 0xa00 ||
        !ReadAt(f.get(), part, ncch, sizeof ncch, total) || memcmp(ncch + 0x100, "NCCH", 4))
        return error = "Invalid cartridge program partition", false;
    const uint64_t id = U64(ncch + 0x118);
    if (!expectedTitle || id != expectedTitle || U64(card + 0x108) != id)
        return error = "The 3DS file does not match the selected game", false;
    // Only accept images explicitly marked plain; never alter the source file.
    if (!(ncch[0x18f] & 4)) return error = "A plain 3DS dump is required", false;
    const uint64_t exefsAt = uint64_t(U32(ncch + 0x1a0)) * unit;
    const uint64_t exefsSize = uint64_t(U32(ncch + 0x1a4)) * unit;
    const uint64_t romAt = uint64_t(U32(ncch + 0x1b0)) * unit;
    const uint64_t romSize = uint64_t(U32(ncch + 0x1b4)) * unit;
    if (!U32(ncch + 0x180) || exefsSize < sizeof exefs || !Range(exefsAt, exefsSize, partSize) ||
        !Range(romAt, romSize, partSize) || romSize < sizeof ivfc)
        return error = "Invalid program or RomFS bounds", false;
    CartridgeData prepared;
    prepared.titleId = id;
    prepared.sourcePath = path;
    prepared.exheader.resize(0x800);
    if (!ReadAt(f.get(), part + 0x200, prepared.exheader.data(), prepared.exheader.size(), total) ||
        !ReadAt(f.get(), part + exefsAt, exefs, sizeof exefs, total) ||
        !ReadAt(f.get(), part + romAt, ivfc, sizeof ivfc, total) || memcmp(ivfc, "IVFC", 4))
        return error = "Cannot read the cartridge's program or RomFS header", false;
    if (U64(prepared.exheader.data() + 0x200) != id)
        return error = "The program header does not match the cartridge", false;
    uint64_t codeAt = 0, codeSize = 0;
    for (int i = 0; i < 10; ++i) {
        const uint8_t* e = exefs + i * 16;
        if (memcmp(e, ".code\0\0\0", 8)) continue;
        codeAt = uint64_t(U32(e + 8)) + 0x200; codeSize = U32(e + 12);
        break;
    }
    if (!codeSize || codeSize > (64u << 20) || !Range(codeAt, codeSize, exefsSize))
        return error = "Invalid program code bounds", false;
    std::vector<uint8_t> packed(static_cast<size_t>(codeSize));
    if (!ReadAt(f.get(), part + exefsAt + codeAt, packed.data(), packed.size(), total))
        return error = "Cannot read program code", false;
    if (prepared.exheader[0x0d] & 1) {
        if (!Unpack(packed, prepared.code)) return error = "Cannot unpack program code", false;
    } else prepared.code = std::move(packed);
    const uint32_t shift = U32(ivfc + 0x4c);
    if (shift > 24) return error = "Invalid RomFS block size", false;
    const uint64_t block = uint64_t(1) << shift;
    const uint64_t level = (0x60ull + U32(ivfc + 8) + block - 1) & ~(block - 1);
    prepared.romfsSize = U64(ivfc + 0x44);
    if (!prepared.romfsSize || !Range(level, prepared.romfsSize, romSize))
        return error = "Invalid RomFS image bounds", false;
    prepared.romfsOffset = part + romAt + level;
    result = std::move(prepared);
    return true;
}
}

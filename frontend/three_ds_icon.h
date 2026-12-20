#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace ThreeDsIcon {
inline uint32_t Word(const unsigned char* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
inline bool Decode(const std::vector<unsigned char>& smdh, uint32_t (&out)[32 * 32]) {
    if (smdh.size() < 0x24c0 + 48 * 48 * 2 || memcmp(smdh.data(), "SMDH", 4)) return false;
    uint32_t pixels[48 * 48];
    const unsigned char* p = smdh.data() + 0x24c0;
    for (int tile = 0; tile < 36; ++tile)
        for (int i = 0; i < 64; ++i, p += 2) {
            int x = 0, y = 0;
            for (int b = 0; b < 3; ++b) {
                x |= ((i >> (2 * b)) & 1) << b;
                y |= ((i >> (2 * b + 1)) & 1) << b;
            }
            const uint32_t v = p[0] | uint32_t(p[1]) << 8;
            const uint32_t r = (v >> 11) * 255 / 31, g = ((v >> 5) & 63) * 255 / 63, blue = (v & 31) * 255 / 31;
            pixels[(tile / 6 * 8 + y) * 48 + tile % 6 * 8 + x] = 0xff000000u | r << 16 | g << 8 | blue;
        }
    for (int y = 0; y < 32; ++y)
        for (int x = 0; x < 32; ++x) out[y * 32 + x] = pixels[(y * 48 / 32) * 48 + x * 48 / 32];
    return true;
}
inline bool FromFile(const std::string& path, std::vector<unsigned char>& data) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    data.resize(0x36c0);
    const bool ok = fread(data.data(), 1, data.size(), f) == data.size();
    fclose(f);
    return ok;
}
// Read only the plain icon entry; no changes are made to the cartridge.
inline bool FromCartridge(const std::string& path, std::vector<unsigned char>& data) {
    struct stat st;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    const bool regular = stat(path.c_str(), &st) == 0 && st.st_size >= 0;
    const uint64_t total = regular ? uint64_t(st.st_size) : 0;
    auto read = [&](uint64_t at, void* buf, size_t n) {
        return at <= total && n <= total - at && at <= INT64_MAX &&
               fseeko(f, static_cast<off_t>(at), SEEK_SET) == 0 && fread(buf, 1, n, f) == n;
    };
    unsigned char card[512], ncch[512], exefs[512];
    bool ok = read(0, card, sizeof card) && !memcmp(card + 0x100, "NCSD", 4);
    const uint64_t part = ok ? uint64_t(Word(card + 0x120)) * 512 : 0;
    const uint64_t partSize = ok ? uint64_t(Word(card + 0x124)) * 512 : 0;
    ok = ok && part && part <= total && partSize <= total - part && partSize >= 512 &&
         read(part, ncch, sizeof ncch) && !memcmp(ncch + 0x100, "NCCH", 4) && (ncch[0x18f] & 4);
    const uint64_t at = ok ? uint64_t(Word(ncch + 0x1a0)) * 512 : 0;
    const uint64_t size = ok ? uint64_t(Word(ncch + 0x1a4)) * 512 : 0;
    ok = ok && at <= partSize && size <= partSize - at && size >= 512 && read(part + at, exefs, sizeof exefs);
    bool found = false;
    if (ok) for (int i = 0; i < 10; ++i) {
        const unsigned char* e = exefs + i * 16;
        if (memcmp(e, "icon\0\0\0\0", 8)) continue;
        const uint64_t off = uint64_t(Word(e + 8)) + 512, len = Word(e + 12);
        if (len >= 0x36c0 && off <= size && len <= size - off) {
            data.resize(0x36c0);
            found = read(part + at + off, data.data(), data.size());
        }
        break;
    }
    fclose(f);
    return found;
}
}

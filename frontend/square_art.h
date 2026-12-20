#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace SquareArt {
// Fit RGBA into a black square without stretching or changing the source.
inline bool Fit(const unsigned char* rgba, int width, int height, int side, std::vector<uint8_t>& rgb) {
    if (!rgba || width <= 0 || height <= 0 || side <= 0 || side > 4096) return false;
    const int drawW = std::max(1, int(int64_t(width) * side / std::max(width, height)));
    const int drawH = std::max(1, int(int64_t(height) * side / std::max(width, height)));
    const int left = (side - drawW) / 2, top = (side - drawH) / 2;
    rgb.assign(size_t(side) * side * 3, 0);
    for (int y = 0; y < drawH; ++y)
        for (int x = 0; x < drawW; ++x) {
            const int sx = int(int64_t(x) * width / drawW), sy = int(int64_t(y) * height / drawH);
            const unsigned char* p = rgba + (size_t(sy) * width + sx) * 4;
            uint8_t* out = &rgb[(size_t(top + y) * side + left + x) * 3];
            for (int c = 0; c < 3; ++c) out[c] = uint8_t((unsigned(p[c]) * p[3] + 127) / 255);
        }
    return true;
}
}

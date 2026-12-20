#include "../frontend/square_art.h"
#include <cassert>
#include <cstdio>
#include <vector>

int main() {
    std::vector<unsigned char> pixels(2 * 4 * 4, 255);
    std::vector<uint8_t> out;
    assert(SquareArt::Fit(pixels.data(), 2, 4, 8, out));
    assert(out.size() == 8 * 8 * 3);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) {
            const auto* p = &out[(y * 8 + x) * 3];
            assert(p[0] == (x >= 2 && x < 6 ? 255 : 0));
        }
    pixels[3] = 0;
    assert(SquareArt::Fit(pixels.data(), 4, 2, 8, out));
    assert(out[0] == 0 && out[(2 * 8) * 3] == 0);
    assert(!SquareArt::Fit(nullptr, 1, 1, 8, out));
    std::puts("Square contain preserves aspect and adds borders.");
}

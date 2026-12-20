#include "../frontend/three_ds_icon.h"
#include <cassert>
#include <cstdio>
#include <vector>
int main(int argc, char** argv) {
    assert(argc == 3);
    std::vector<unsigned char> a, b;
    assert(ThreeDsIcon::FromCartridge(argv[1], a));
    assert(ThreeDsIcon::FromFile(argv[2], b));
    assert(a == b);
    uint32_t pixels[1024] = {};
    assert(ThreeDsIcon::Decode(a, pixels));
    bool different = false;
    for (uint32_t pixel : pixels) {
        assert((pixel >> 24) == 255);
        different |= pixel != pixels[0];
    }
    assert(different);
    a[0] = 0;
    assert(!ThreeDsIcon::Decode(a, pixels));
    std::puts("3DS ROM icon matches extracted SMDH and decodes.");
}

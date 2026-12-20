#include "../frontend/repel_counter.h"
#include <cassert>
#include <cstdint>
#include <initializer_list>

int main()
{
    uint32_t save = 0x02020000;
    uint32_t readAddress = 0;
    int pointerReads = 0, valueReads = 0;
    auto read32 = [&](uint32_t address) { assert(address == 0x03005d8c); ++pointerReads; return save; };
    auto read16 = [&](uint32_t address) { readAddress = address; ++valueReads; return 250u; };
    assert(GbaRepel::ReadEmerald(0, read32, read16) == -1);
    assert(pointerReads == 0 && valueReads == 0);
    assert(GbaRepel::ReadEmerald(0x1f1c08fb, read32, read16) == 250);
    assert(readAddress == save + 0x13de);
    for (uint32_t invalid : {0u, 0x03000000u, 0x02000001u, 0x0203f000u})
    {
        save = invalid;
        const int before = valueReads;
        assert(GbaRepel::ReadEmerald(0x1f1c08fb, read32, read16) == -1);
        assert(valueReads == before);
    }
}

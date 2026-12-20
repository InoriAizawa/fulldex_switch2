// Read the US/European retail Emerald Repel variable without executing game code.
#pragma once
#include <cstdint>

namespace GbaRepel
{
template<typename Read32, typename Read16>
int ReadEmerald(uint32_t romCrc, Read32 read32, Read16 read16)
{
    // Only this exact retail ROM has been verified; don't guess a hack's layout.
    if (romCrc != 0x1f1c08fbu) return -1;
    const uint32_t save = read32(0x03005d8cu);
    constexpr uint32_t offset = 0x139cu + (0x4021u - 0x4000u) * 2u;
    // SaveBlock1 is in EWRAM. Reject uninitialised, unaligned or out-of-range pointers.
    if ((save & 3u) || save < 0x02000000u || save > 0x02040000u - offset - 2u) return -1;
    return (int)(read16(save + offset) & 0xffffu);
}
}

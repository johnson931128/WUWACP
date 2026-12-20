#include "wuwacp/memory/ram.hpp"
using namespace wuwacp;
int exercise(std::uint64_t &) {
    Ram ram(65536);
    for (unsigned a = 0; a < 65536; a += 8)
        if (ram.write_u64(a, 0x12340000ULL + a) != MemoryError::None)
            return 1;
    for (unsigned a = 0; a < 65536; a += 8)
        if (ram.read_u64(a, AccessType::Load).value != 0x12340000ULL + a)
            return 2;
    return ram.read_u8(3, AccessType::Load).value == 0x12 &&
                   ram.write_u16(1, 0) == MemoryError::Misaligned && ram.dma(UINT64_MAX, 8).empty() &&
                   ram.dma(65535, 2).empty()
               ? 0
               : 3;
}

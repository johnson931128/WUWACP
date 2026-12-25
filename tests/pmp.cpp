#include "wuwacp/cpu/csr.hpp"
#include "wuwacp/memory/mmu.hpp"
#include "wuwacp/memory/ram.hpp"
using namespace wuwacp;
int exercise(std::uint64_t &) {
    CsrFile c;
    c.reset();
    c.pmp.enabled = true;
    auto &p = c.pmp;
    constexpr auto r = AccessType::Load, w = AccessType::Store, x = AccessType::Fetch;
    if (p.permits(0, 1, r, false) || !p.permits(0, 1, r, true))
        return 1;
    // Locked TOR [0,16) read-only, NA4 [16,20) RX, NAPOT [32,48) RW.
    if (!c.write(0x3b0, 4) || !c.write(0x3b1, 4) || !c.write(0x3b2, 9) || !c.write(0x3a0, 0x1b1589))
        return 2;
    if (p.permits(0, 4, w, true) || !p.permits(0, 4, r, false) || p.permits(12, 8, r, true))
        return 3;
    if (!p.permits(16, 4, x, false) || p.permits(20, 1, x, false) || !p.permits(40, 8, w, false) ||
        p.permits(48, 1, r, false))
        return 4;
    if (!c.write(0x3b0, 0) || !c.write(0x3a0, 0) || c.read(0x3b0) != 4 || c.read(0x3a0) != 0x89)
        return 5;
    c.mode = Mode::Supervisor;
    if (c.read(0x3a0) || c.write(0x3b0, 0))
        return 6;
    Ram ram(8192);
    Mmu m(ram, c);
    if (m.write_u32(0, 1) != MemoryError::AccessFault || !m.read_u32(0, r).ok())
        return 7;
    c.reg[csr_addr::kSatp] = (8ULL << 60) | 1;
    if (m.read_u32(0, r).error != MemoryError::AccessFault)
        return 8;
    return 0;
}

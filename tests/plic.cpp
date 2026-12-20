#include "wuwacp/devices/plic.hpp"
#include <iostream>
using namespace wuwacp;
int exercise(std::uint64_t &) {
    Plic p;
    constexpr unsigned claim = 0x200004, enable = 0x2000, threshold = 0x200000;
    p.write(4, 2);
    p.write(40, 2);
    p.line(10, true);
    p.line(1, true);
    if (p.asserted())
        return 1;
    p.write(enable, 1026);
    p.write(threshold, 2);
    if (p.asserted() || p.read(claim) != 1 || p.read(claim) != 10 || p.read(claim))
        return 2;
    p.line(10, false);
    p.write(claim, 10);
    p.write(claim, 1);
    p.write(threshold, 0);
    if (!p.asserted() || p.read(claim) != 1)
        return 3;
    p.line(1, false);
    p.write(claim, 1);
    if (p.asserted() || p.read(claim) || p.read_u32(2, AccessType::Load).ok())
        return 4;
    return 0;
}

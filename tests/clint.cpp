#include "wuwacp/devices/clint.hpp"
using namespace wuwacp;
int exercise(std::uint64_t &) {
    Clint device;
    CsrFile c;
    c.reset();
    auto &pending = c.reg[csr_addr::kMip];
    device.write(0x4004, 0);
    device.write(0x4000, 2);
    device.tick(c);
    if (pending || c.time != 1)
        return 1;
    device.tick(c);
    if (pending != 128 || device.read_u64(0xbff8, AccessType::Load).value != 2)
        return 2;
    if (device.write_u64(0x4000, UINT64_MAX) != MemoryError::None)
        return 3;
    device.write(0, 1);
    device.tick(c);
    if (pending != 8)
        return 4;
    device.write(0, 0);
    device.tick(c);
    if (pending)
        return 5;
    return device.read_u64(0x4000, AccessType::Fetch).ok() ? 6 : 0;
}

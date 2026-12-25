#include "wuwacp/memory/rom.hpp"
#include "wuwacp/cpu/hart.hpp"
#include "wuwacp/memory/physical_bus.hpp"
using namespace wuwacp;
int exercise(std::uint64_t &retired) {
    constexpr auto dtb = 0x87e00000u, fw = 0x80000000u;
    auto rom = Rom::reset_rom(fw, dtb);
    PhysicalBus bus;
    if (!bus.map(Rom::reset_base, 4096, rom))
        return 1;
    Hart h;
    h.reset(Rom::reset_base);
    h.csrs().pmp.enabled = true;
    for (int i = 0; i < 6; ++i) {
        if (!h.step(bus).retired())
            return 2;
        ++retired;
    }
    if (h.pc() != fw || h.csrs().mode != Mode::Machine || h.read_register(10) != 0 ||
        h.read_register(11) != dtb)
        return 3;
    auto info = h.read_register(12);
    if (bus.read_u64(info, AccessType::Load).value != 0x4942534f ||
        bus.read_u64(info + 16, AccessType::Load).value != Rom::flash_base ||
        bus.read_u64(info + 24, AccessType::Load).value != 1)
        return 4;
    if (bus.write_u64(info, 1) != MemoryError::AccessFault || rom.read_u32(4096, AccessType::Fetch).ok())
        return 5;
    return 0;
}

#include "wuwacp/memory/physical_bus.hpp"
#include "wuwacp/memory/ram.hpp"
using namespace wuwacp;
int exercise(std::uint64_t &) {
    Ram a(16), b(16);
    PhysicalBus bus;
    if (!bus.map(0, 16, a) || !bus.map(16, 16, b) || bus.map(8, 16, b))
        return 1;
    if (bus.write_u64(16, 123) != MemoryError::None || b.read_u64(0, AccessType::Load).value != 123)
        return 2;
    return bus.write_u32(14, 1) == MemoryError::AccessFault && !bus.map(UINT64_MAX, 2, a) ? 0 : 3;
}

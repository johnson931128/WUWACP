#include "wuwacp/memory/physical_bus.hpp"

#include <limits>

namespace wuwacp {

bool PhysicalBus::map(std::uint64_t base, std::uint64_t size, MemoryInterface& target) {
    if (size == 0 || size - 1 > std::numeric_limits<std::uint64_t>::max() - base) {
        return false;
    }

    // Compare offsets from the lower base. No exclusive end can wrap.
    for (const auto& region : regions_) {
        const bool overlaps = base >= region.base
            ? base - region.base < region.size
            : region.base - base < size;
        if (overlaps) return false;
    }

    regions_.push_back({base, size, &target});
    return true;
}

const PhysicalBus::Region* PhysicalBus::find_region(std::uint64_t addr, std::uint64_t width) const noexcept {
    for (const auto& region : regions_) {
        if (addr >= region.base && width <= region.size && addr - region.base <= region.size - width) {
            return &region;
        }
    }
    return nullptr;
}

template<class T>
MemoryResult<T> PhysicalBus::route_read(
    std::uint64_t addr, AccessType type, MemoryResult<T> (MemoryInterface::*read)(std::uint64_t, AccessType)
) {
    const auto* region = find_region(addr, sizeof(T));
    if (region == nullptr) return MemoryResult<T>::failure(MemoryError::AccessFault);
    return (region->target->*read)(addr - region->base, type);
}

template<class T>
MemoryError PhysicalBus::route_write(
    std::uint64_t addr, T value, MemoryError (MemoryInterface::*write)(std::uint64_t, T)
) {
    const auto* region = find_region(addr, sizeof(T));
    if (region == nullptr) return MemoryError::AccessFault;
    return (region->target->*write)(addr - region->base, value);
}

MemoryResult<std::uint8_t> PhysicalBus::read_u8(std::uint64_t addr, AccessType type) {
    return route_read(addr, type, &MemoryInterface::read_u8);
}

MemoryResult<std::uint16_t> PhysicalBus::read_u16(std::uint64_t addr, AccessType type) {
    return route_read(addr, type, &MemoryInterface::read_u16);
}

MemoryResult<std::uint32_t> PhysicalBus::read_u32(std::uint64_t addr, AccessType type) {
    return route_read(addr, type, &MemoryInterface::read_u32);
}

MemoryResult<std::uint64_t> PhysicalBus::read_u64(std::uint64_t addr, AccessType type) {
    return route_read(addr, type, &MemoryInterface::read_u64);
}

MemoryError PhysicalBus::write_u8(std::uint64_t addr, std::uint8_t value) {
    return route_write(addr, value, &MemoryInterface::write_u8);
}

MemoryError PhysicalBus::write_u16(std::uint64_t addr, std::uint16_t value) {
    return route_write(addr, value, &MemoryInterface::write_u16);
}

MemoryError PhysicalBus::write_u32(std::uint64_t addr, std::uint32_t value) {
    return route_write(addr, value, &MemoryInterface::write_u32);
}

MemoryError PhysicalBus::write_u64(std::uint64_t addr, std::uint64_t value) {
    return route_write(addr, value, &MemoryInterface::write_u64);
}

} // namespace wuwacp

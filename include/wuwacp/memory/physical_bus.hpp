#pragma once

#include "wuwacp/memory/memory_interface.hpp"

#include <vector>

namespace wuwacp {

// Routes guest physical accesses to non-owning, offset-addressed endpoints.
class PhysicalBus final : public MemoryInterface {
public:
    // Register [base, base + size). The target must outlive the mapping.
    // Reject empty, wrapping, or overlapping regions without changing the map.
    [[nodiscard]] bool map(std::uint64_t base, std::uint64_t size, MemoryInterface& target);

    [[nodiscard]] MemoryResult<std::uint8_t> read_u8(std::uint64_t addr, AccessType type) override;
    [[nodiscard]] MemoryResult<std::uint16_t> read_u16(std::uint64_t addr, AccessType type) override;
    [[nodiscard]] MemoryResult<std::uint32_t> read_u32(std::uint64_t addr, AccessType type) override;
    [[nodiscard]] MemoryResult<std::uint64_t> read_u64(std::uint64_t addr, AccessType type) override;

    [[nodiscard]] MemoryError write_u8(std::uint64_t addr, std::uint8_t value) override;
    [[nodiscard]] MemoryError write_u16(std::uint64_t addr, std::uint16_t value) override;
    [[nodiscard]] MemoryError write_u32(std::uint64_t addr, std::uint32_t value) override;
    [[nodiscard]] MemoryError write_u64(std::uint64_t addr, std::uint64_t value) override;

private:
    struct Region {
        std::uint64_t base;
        std::uint64_t size;
        MemoryInterface* target;
    };

    [[nodiscard]] const Region* find_region(std::uint64_t addr, std::uint64_t width) const noexcept;

    template<class T>
    MemoryResult<T> route_read(std::uint64_t addr, AccessType type,
                               MemoryResult<T> (MemoryInterface::*read)(std::uint64_t, AccessType));

    template<class T>
    MemoryError route_write(std::uint64_t addr, T value,
                            MemoryError (MemoryInterface::*write)(std::uint64_t, T));

    std::vector<Region> regions_;
};

} // namespace wuwacp

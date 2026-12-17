#include "wuwacp/memory/physical_bus.hpp"

#include <iostream>
#include <limits>
#include <string_view>

namespace {

using wuwacp::AccessType;
using wuwacp::MemoryError;
using wuwacp::MemoryInterface;
using wuwacp::MemoryResult;

int failures = 0;

void check(bool condition, std::string_view description) {
    if (!condition) {
        std::cerr << "[FAIL] " << description << '\n';
        ++failures;
    }
}

class Endpoint final : public MemoryInterface {
public:
    MemoryResult<std::uint8_t> read_u8(std::uint64_t offset, AccessType type) override {
        return load<std::uint8_t>(offset, type);
    }
    MemoryError write_u8(std::uint64_t offset, std::uint8_t data) override {
        return store(offset, data);
    }
    MemoryResult<std::uint16_t> read_u16(std::uint64_t offset, AccessType type) override {
        return load<std::uint16_t>(offset, type);
    }
    MemoryError write_u16(std::uint64_t offset, std::uint16_t data) override {
        return store(offset, data);
    }
    MemoryResult<std::uint32_t> read_u32(std::uint64_t offset, AccessType type) override {
        return load<std::uint32_t>(offset, type);
    }
    MemoryError write_u32(std::uint64_t offset, std::uint32_t data) override {
        return store(offset, data);
    }
    MemoryResult<std::uint64_t> read_u64(std::uint64_t offset, AccessType type) override {
        return load<std::uint64_t>(offset, type);
    }
    MemoryError write_u64(std::uint64_t offset, std::uint64_t data) override {
        return store(offset, data);
    }

    unsigned calls = 0;
    std::uint64_t offset = 0;
    std::size_t width = 0;
    std::uint64_t value = 0;
    AccessType access = AccessType::Load;
    MemoryError error = MemoryError::None;

private:
    template<class T>
    MemoryResult<T> load(std::uint64_t address, AccessType type) {
        ++calls;
        offset = address;
        width = sizeof(T);
        access = type;
        return error == MemoryError::None
            ? MemoryResult<T>::success(static_cast<T>(value))
            : MemoryResult<T>::failure(error);
    }

    template<class T>
    MemoryError store(std::uint64_t address, T data) {
        ++calls;
        offset = address;
        width = sizeof(T);
        value = data;
        access = AccessType::Store;
        return error;
    }
};

} // namespace

int main() {
    using wuwacp::PhysicalBus;

    constexpr std::uint64_t base = 0x1000;
    constexpr auto top = std::numeric_limits<std::uint64_t>::max();
    Endpoint first, next, high;
    PhysicalBus bus;

    check(!bus.map(base, 0, first), "empty region is rejected");
    check(!bus.map(top, 2, high), "wrapping region is rejected");
    check(bus.map(base, 16, first), "map first region");
    check(!bus.map(base, 1, next), "same base is rejected");
    check(!bus.map(base + 15, 2, next), "overlap with the end is rejected");
    check(!bus.map(base - 1, 2, next), "overlap with the beginning is rejected");
    check(bus.map(base + 16, 4, next), "adjacent region maps");
    check(bus.map(top, 1, high), "the final physical byte can be mapped");

    constexpr std::uint64_t data = 0xffeeddccbbaa9988;
    check(bus.write_u64(base + 8, data) == MemoryError::None, "write ending at last byte fits");
    check(first.calls == 1 && first.offset == 8 && first.width == 8 && first.value == data,
          "forwards the original width and full value at a relative offset");
    const auto fetched = bus.read_u32(base + 4, AccessType::Fetch);
    check(fetched.ok() && fetched.value == 0xbbaa9988, "forwards read result");
    check(first.calls == 2 && first.offset == 4 && first.width == 4 && first.access == AccessType::Fetch,
          "fetch type is preserved");
    check(bus.write_u8(base + 16, 0) == MemoryError::None, "next region at boundary");
    const auto zero = bus.read_u8(base + 16, AccessType::Load);
    check(zero.ok() && zero.value == 0 && next.offset == 0 && next.calls == 2,
          "zero byte is a successful read at an adjacent region");
    check(bus.read_u16(base + 15, AccessType::Load).error == MemoryError::AccessFault,
          "a read may not cross into an adjacent region");
    check(bus.write_u32(base + 14, 1) == MemoryError::AccessFault,
          "a write may not cross into an adjacent region");
    check(bus.write_u64(base + 16, 1) == MemoryError::AccessFault,
          "width larger than the whole region faults");
    check(bus.read_u8(base - 1, AccessType::Load).error == MemoryError::AccessFault
          && bus.write_u8(base + 20, 1) == MemoryError::AccessFault, "unmapped reads and writes fault");
    check(first.calls == 2 && next.calls == 2, "rejected requests never call either endpoint");

    check(bus.read_u8(top, AccessType::Load).ok() && high.calls == 1 && high.offset == 0,
          "no arithmetic wrap for a byte at the top of the address space");
    check(bus.read_u16(top, AccessType::Load).error == MemoryError::AccessFault && high.calls == 1,
          "wrapping access does not reach the endpoint");

    first.error = MemoryError::Misaligned;
    check(bus.read_u16(base + 1, AccessType::Load).error == MemoryError::Misaligned,
          "in-region target errors are preserved");
    return failures == 0 ? 0 : 1;
}

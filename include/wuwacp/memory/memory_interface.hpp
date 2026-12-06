#pragma once

#include <cstdint>

namespace wuwacp {

// Distinguishes instruction fetch from data load/store so future MMU
// implementations can check execute/read/write permissions and report
// exact RISC-V fault causes.
enum class AccessType : std::uint8_t {
    Fetch,
    Load,
    Store,
};

enum class MemoryError : std::uint8_t {
    None = 0,
    Misaligned,
    AccessFault,
    PageFault,
};

template <typename T>
struct MemoryResult {
    T value{};
    MemoryError error = MemoryError::None;

    [[nodiscard]] constexpr bool ok() const noexcept {
        return error == MemoryError::None;
    }

    [[nodiscard]] static constexpr MemoryResult success(T v) noexcept {
        return MemoryResult{v, MemoryError::None};
    }

    [[nodiscard]] static constexpr MemoryResult failure(MemoryError err) noexcept {
        return MemoryResult{T{}, err};
    }
};

// Abstract guest memory boundary used by Hart and Executor.
// All multi-byte accesses use little-endian byte order. Implementations must
// validate bounds, address overflow/wraparound, and alignment without causing
// host undefined behavior.
class MemoryInterface {
public:
    virtual ~MemoryInterface() = default;

    [[nodiscard]] virtual MemoryResult<std::uint8_t> read_u8(
        std::uint64_t address,
        AccessType access_type
    ) = 0;

    [[nodiscard]] virtual MemoryResult<std::uint16_t> read_u16(
        std::uint64_t address,
        AccessType access_type
    ) = 0;

    [[nodiscard]] virtual MemoryResult<std::uint32_t> read_u32(
        std::uint64_t address,
        AccessType access_type
    ) = 0;

    [[nodiscard]] virtual MemoryResult<std::uint64_t> read_u64(
        std::uint64_t address,
        AccessType access_type
    ) = 0;

    [[nodiscard]] virtual MemoryError write_u8(
        std::uint64_t address,
        std::uint8_t value
    ) = 0;

    [[nodiscard]] virtual MemoryError write_u16(
        std::uint64_t address,
        std::uint16_t value
    ) = 0;

    [[nodiscard]] virtual MemoryError write_u32(
        std::uint64_t address,
        std::uint32_t value
    ) = 0;

    [[nodiscard]] virtual MemoryError write_u64(
        std::uint64_t address,
        std::uint64_t value
    ) = 0;
};

} // namespace wuwacp

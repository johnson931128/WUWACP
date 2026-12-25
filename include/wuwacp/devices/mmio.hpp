#pragma once
#include "wuwacp/memory/memory_interface.hpp"
namespace wuwacp {
class Mmio32 : public MemoryInterface {
  public:
    virtual std::uint32_t read(std::uint32_t offset) = 0;
    virtual void write(std::uint32_t offset, std::uint32_t value) = 0;
    MemoryResult<std::uint32_t> read_u32(std::uint64_t a, AccessType type) final {
        using Result = MemoryResult<std::uint32_t>;
        if (a % 4)
            return Result::failure(MemoryError::Misaligned);
        if (type != AccessType::Load || a > UINT32_MAX)
            return Result::failure(MemoryError::AccessFault);
        return Result::success(read(static_cast<std::uint32_t>(a)));
    }
    MemoryError write_u32(std::uint64_t a, std::uint32_t v) final {
        if (a % 4)
            return MemoryError::Misaligned;
        if (a > UINT32_MAX)
            return MemoryError::AccessFault;
        write(static_cast<std::uint32_t>(a), v);
        return MemoryError::None;
    }
    MemoryResult<std::uint8_t> read_u8(std::uint64_t, AccessType) final {
        return MemoryResult<std::uint8_t>::failure(MemoryError::AccessFault);
    }
    MemoryError write_u8(std::uint64_t, std::uint8_t) final { return MemoryError::AccessFault; }
    MemoryResult<std::uint16_t> read_u16(std::uint64_t, AccessType) final {
        return MemoryResult<std::uint16_t>::failure(MemoryError::AccessFault);
    }
    MemoryError write_u16(std::uint64_t, std::uint16_t) final { return MemoryError::AccessFault; }
    MemoryResult<std::uint64_t> read_u64(std::uint64_t, AccessType) override {
        return MemoryResult<std::uint64_t>::failure(MemoryError::AccessFault);
    }
    MemoryError write_u64(std::uint64_t, std::uint64_t) override { return MemoryError::AccessFault; }
};
} // namespace wuwacp

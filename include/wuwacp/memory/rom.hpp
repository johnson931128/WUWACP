#pragma once
#include "wuwacp/memory/memory_interface.hpp"
#include <vector>
namespace wuwacp {
class Rom final : public MemoryInterface {
  public:
    static constexpr unsigned reset_base = 0x1000, flash_base = 0x20000000,
                              flash_size = 32 * 1024 * 1024;
    explicit Rom(std::vector<std::uint8_t> bytes);
    static Rom reset_rom(std::uint64_t firmware, std::uint64_t dtb);
    MemoryResult<std::uint8_t> read_u8(std::uint64_t, AccessType) override;
    MemoryError write_u8(std::uint64_t, std::uint8_t) override { return MemoryError::AccessFault; }
    MemoryResult<std::uint16_t> read_u16(std::uint64_t, AccessType) override;
    MemoryError write_u16(std::uint64_t, std::uint16_t) override { return MemoryError::AccessFault; }
    MemoryResult<std::uint32_t> read_u32(std::uint64_t, AccessType) override;
    MemoryError write_u32(std::uint64_t, std::uint32_t) override { return MemoryError::AccessFault; }
    MemoryResult<std::uint64_t> read_u64(std::uint64_t, AccessType) override;
    MemoryError write_u64(std::uint64_t, std::uint64_t) override { return MemoryError::AccessFault; }

  private:
    std::vector<std::uint8_t> bytes_;
    template <class T> MemoryResult<T> read(std::uint64_t a, AccessType type) const;
};
} // namespace wuwacp

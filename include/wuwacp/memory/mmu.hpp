#pragma once
#include "wuwacp/cpu/csr.hpp"
#include "wuwacp/memory/memory_interface.hpp"
namespace wuwacp {
class Mmu final : public MemoryInterface {
  public:
    Mmu(MemoryInterface &bus, const CsrFile &c) : bus_(bus), c_(c) {}
    MemoryResult<std::uint64_t> translate(std::uint64_t va, AccessType type, unsigned width);
    MemoryResult<std::uint8_t> read_u8(std::uint64_t, AccessType) override;
    MemoryError write_u8(std::uint64_t, std::uint8_t) override;
    MemoryResult<std::uint16_t> read_u16(std::uint64_t, AccessType) override;
    MemoryError write_u16(std::uint64_t, std::uint16_t) override;
    MemoryResult<std::uint32_t> read_u32(std::uint64_t, AccessType) override;
    MemoryError write_u32(std::uint64_t, std::uint32_t) override;
    MemoryResult<std::uint64_t> read_u64(std::uint64_t, AccessType) override;
    MemoryError write_u64(std::uint64_t, std::uint64_t) override;

  private:
    MemoryInterface &bus_;
    const CsrFile &c_;
};
} // namespace wuwacp

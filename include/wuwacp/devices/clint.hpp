#pragma once
#include "wuwacp/devices/mmio.hpp"
#include "wuwacp/cpu/csr.hpp"
namespace wuwacp {
class Clint final : public Mmio32 {
  public:
    static constexpr unsigned base = 0x2000000, extent = 0x10000;
    std::uint64_t delivered = 0;
    std::uint64_t time = 0, compare = UINT64_MAX;
    bool software = false;
    void tick(CsrFile &c);
    std::uint32_t read(std::uint32_t) override;
    void write(std::uint32_t, std::uint32_t) override;
    MemoryResult<std::uint64_t> read_u64(std::uint64_t, AccessType) override;
    MemoryError write_u64(std::uint64_t, std::uint64_t) override;
};
} // namespace wuwacp

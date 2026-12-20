#pragma once
#include "wuwacp/devices/mmio.hpp"
#include <array>
namespace wuwacp {
// One supervisor context, interrupt IDs 1 through 31.
class Plic final : public Mmio32 {
  public:
    static constexpr unsigned base = 0xc000000, extent = 0x400000;
    void line(unsigned id, bool level);
    bool asserted() const;
    std::uint32_t read(std::uint32_t offset) override;
    void write(std::uint32_t offset, std::uint32_t value) override;

  private:
    unsigned select() const;
    std::array<unsigned, 32> priority_{};
    unsigned enabled_ = 0, pending_ = 0, level_ = 0, claimed_ = 0, threshold_ = 0;
};
} // namespace wuwacp

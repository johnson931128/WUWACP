#pragma once
#include <array>
#include <cstdint>
#include "wuwacp/memory/memory_interface.hpp"
namespace wuwacp {
// RV64, 16 entries, four-byte granularity, 56-bit physical addresses.
class Pmp {
  public:
    bool enabled = false;
    bool implements(unsigned csr) const;
    std::uint64_t read(unsigned csr) const;
    void write(unsigned csr, std::uint64_t value);
    bool permits(std::uint64_t address, unsigned width, AccessType type, bool machine) const;

  private:
    std::array<unsigned char, 16> config_{};
    std::array<std::uint64_t, 16> address_{};
};
} // namespace wuwacp

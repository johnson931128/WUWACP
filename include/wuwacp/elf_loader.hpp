#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace wuwacp {

struct ElfImage {
    std::vector<std::uint8_t> ram;
    std::uint64_t entry;
};

// Static RV64 executables for the current Machine. Throws std::invalid_argument
// on malformed or unsupported input, before any guest state is modified.
[[nodiscard]] ElfImage load_elf(std::span<const std::uint8_t> file, bool direct = false);

} // namespace wuwacp

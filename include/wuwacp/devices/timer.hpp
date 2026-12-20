#pragma once
#include "wuwacp/cpu/hart.hpp"
namespace wuwacp {
struct Timer {
    static constexpr unsigned frequency = 10000000;
    static constexpr unsigned stip = 1 << 5;
    std::uint64_t deadline = ~0ULL;
    std::uint64_t wakeups = 0;
    std::uint64_t delivered = 0;
    void tick(CsrFile &c);
    void set(CsrFile &c, std::uint64_t value);
};
} // namespace wuwacp

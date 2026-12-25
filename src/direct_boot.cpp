#include "wuwacp/direct_boot.hpp"

namespace wuwacp {
void direct_sbi(Hart &h, std::uint64_t &deadline) {
    constexpr auto base = 0x10u, timer = 0x54494d45u;
    const auto ext = h.read_register(17), fn = h.read_register(16), arg = h.read_register(10);
    std::uint64_t error = 0, value = 0;
    if (ext == base && fn <= 6) {
        if (fn == 0)
            value = 2; // SBI 0.2
        if (fn == 3)
            value = arg == base || arg == timer;
    } else if (ext == timer && fn == 0)
        deadline = arg;
    else
        error = static_cast<std::uint64_t>(-2);
    h.write_register(10, error);
    h.write_register(11, value);
    h.set_pc(h.pc() + 4);
}
} // namespace wuwacp

#include "wuwacp/devices/timer.hpp"
namespace wuwacp {
void Timer::set(CsrFile &c, std::uint64_t value) {
    deadline = value;
    if (c.time >= deadline)
        c.reg[csr_addr::kMip] |= stip;
    else
        c.reg[csr_addr::kMip] &= ~stip;
}
void Timer::tick(CsrFile &c) {
    ++c.time;
    if (c.time >= deadline)
        c.reg[csr_addr::kMip] |= stip;
}
} // namespace wuwacp

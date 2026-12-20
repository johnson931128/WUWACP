#include "wuwacp/devices/timer.hpp"
namespace wuwacp {
void Timer::set(CsrFile &c, std::uint64_t value) {
    deadline = value;
    if (c.time >= deadline)
        c.reg[0x344] |= stip;
    else
        c.reg[0x344] &= ~stip;
}
void Timer::tick(CsrFile &c) {
    ++c.time;
    if (c.time >= deadline)
        c.reg[0x344] |= stip;
}
} // namespace wuwacp

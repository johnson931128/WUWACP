#include "wuwacp/devices/timer.hpp"
#include <iostream>
#include "wuwacp/machine.hpp"
using namespace wuwacp;
int exercise(std::uint64_t &retired) {
    Timer timer;
    Hart h;
    h.reset(0x42);
    auto &c = h.csrs();
    c.mode = Mode::Supervisor;
    c.reg[0x303] = c.reg[0x304] = 0x222;
    c.reg[0x105] = 0x101;
    timer.set(c, 2);
    timer.tick(c);
    if (c.reg[0x344])
        return 1;
    timer.tick(c);
    if (c.reg[0x344] != 32 || h.pending_interrupt())
        return 2;
    c.reg[0x300] = status::sie;
    if (h.pending_interrupt() != 5)
        return 3;
    c.reg[0x344] |= 0x202;
    if (h.pending_interrupt() != 9)
        return 4;
    c.reg[0x344] = 32;
    h.waiting = true;
    h.enter_trap((1ULL << 63) | 5, 0);
    if (h.pc() != 0x114 || h.waiting || h.pending_interrupt())
        return 5;
    timer.set(c, ~0ULL);
    if (!h.return_from_trap(false) || h.pc() != 0x42 || h.pending_interrupt())
        return 6;
    c.mode = Mode::User;
    c.reg[0x300] = 0;
    timer.set(c, 1);
    if (h.pending_interrupt() != 5)
        return 7;
    // S-mode: enable STIE and SIE, issue SBI TIME(15), WFI, then take STIP.
    std::vector<std::uint8_t> image;
    for (auto insn : {0x02000293u, 0x1042a073u, 0x10016073u, 0x544958b7u, 0xd4588893u, 0x00f00513u,
                      0x00000073u, 0x10500073u}) {
        for (int i = 0; i < 4; ++i)
            image.push_back(static_cast<std::uint8_t>(insn >> (8 * i)));
    }
    Machine m(image, {}, Machine::ram_base, BootMode::Direct);
    retired = m.run(15);
    if (retired != 7 || m.timer_wakeups() != 1 || m.timer_interrupts() != 1 ||
        m.hart().csrs().reg[0x141] != Machine::ram_base + 32 ||
        m.hart().csrs().reg[0x142] != ((1ULL << 63) | 5))
        return 8;
    return 0;
}

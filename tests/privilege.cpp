#include "wuwacp/cpu/hart.hpp"
#include "wuwacp/direct_boot.hpp"
#include <iostream>
using namespace wuwacp;
int main() {
    Hart h;
    h.reset(0x1000);
    auto &c = h.csrs();
    if (!c.write(0x302, 1 << 8) || !c.write(0x105, 0x2001) || !c.write(0x300, status::sie))
        return 1;
    h.enter_trap(8, 9);
    if (c.mode != Mode::Machine || c.reg[0x341] != 0x1000 || !h.return_from_trap(true))
        return 2;
    c.mode = Mode::User;
    if (c.read(0x100) || c.write(0x300, 0) || h.return_from_trap(false))
        return 3;
    h.enter_trap(8, 12);
    if (h.pc() != 0x2000 || c.mode != Mode::Supervisor || c.reg[0x142] != 8 || c.reg[0x143] != 12 ||
        c.reg[0x141] != 0x1000 || !(c.reg[0x300] & status::spie) || c.read(0x300))
        return 4;
    if (!h.return_from_trap(false) || c.mode != Mode::User || h.pc() != 0x1000 ||
        !(c.reg[0x300] & status::sie))
        return 5;
    std::uint64_t deadline = 0;
    h.write_register(17, 0x54494d45);
    h.write_register(10, 123);
    direct_sbi(h, deadline);
    if (deadline != 123 || h.read_register(10) != 0 || h.pc() != 0x1004)
        return 6;
    std::cout << "Privilege and SBI PASS";
}

#include "wuwacp/machine.hpp"
using namespace wuwacp;
int exercise(std::uint64_t &retired) {
    unsigned output = 0;
    // lui t0,0x10000; lbu t1,0(t0); sb t1,0(t0); ebreak
    Machine m({0xb7, 2, 0, 0x10, 3, 0xc3, 2, 0, 0x23, 0x80, 0x62, 0, 0x73, 0, 0x10, 0},
              [&](std::uint8_t b) { output = b; });
    if (!m.enqueue_rx(std::array<std::uint8_t, 1>{42}))
        return 1;
    retired = m.run(5);
    if (retired != 3 || output != 42 || !m.last_step() || !m.last_step()->trap ||
        m.last_step()->trap->cause != ExceptionCode::Breakpoint)
        return 2;
    m.reset();
    return !m.last_step() && m.hart().pc() == Machine::ram_base ? 0 : 3;
}

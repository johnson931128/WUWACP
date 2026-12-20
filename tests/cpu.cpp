#include "wuwacp/cpu/hart.hpp"
#include "wuwacp/memory/ram.hpp"
using namespace wuwacp;
int exercise(std::uint64_t &retired) {
    Ram ram(16);
    Hart h;
    h.reset(0);
    ram.write_u32(0, 0x00150513); // addi a0,a0,1
    ram.write_u32(4, 0xffdff06f); // jal x0,-4
    for (unsigned i = 0; i < 100000; ++i) {
        if (!h.step(ram).retired())
            return 1;
        ++retired;
    }
    return h.pc() == 0 && h.read_register(10) == 50000 && h.read_register(0) == 0 ? 0 : 2;
}

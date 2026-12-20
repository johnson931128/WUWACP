#include "wuwacp/cpu/hart.hpp"
#include "wuwacp/memory/ram.hpp"
using namespace wuwacp;
int exercise(std::uint64_t &retired) {
    Ram ram(16);
    Hart h;
    h.reset(0);
    ram.write_u32(0, 0x3400d073); // csrrwi x0,mscratch,1
    ram.write_u32(4, 0x34002573); // csrrs a0,mscratch,x0
    ram.write_u32(8, 0xf1401073); // read-only mhartid
    for (int i = 0; i < 2; ++i) {
        if (!h.step(ram).retired())
            return 1;
        ++retired;
    }
    const auto denied = h.step(ram);
    if (!denied.trap || denied.trap->cause != ExceptionCode::IllegalInstruction)
        return 2;
    return h.read_register(10) == 1 && h.csrs().read(csr_addr::kMinstret) == retired ? 0 : 3;
}

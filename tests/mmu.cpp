#include "wuwacp/memory/mmu.hpp"
#include "wuwacp/memory/ram.hpp"
#include "wuwacp/cpu/hart.hpp"
#include <iostream>
using namespace wuwacp;
int exercise(std::uint64_t &retired) {
    Ram ram(32768);
    Hart h;
    h.reset(0);
    auto &c = h.csrs();
    c.mode = Mode::Supervisor;
    if (!c.write(0x180, 8ULL << 60))
        return 1;
    Mmu mmu(ram, c);
    auto read = [&](auto va) { return mmu.read_u8(va, AccessType::Load); };
    if (read(0).error != MemoryError::PageFault)
        return 2;
    ram.write_u64(0, 7);
    if (!read(0).ok() || read(1ULL << 38).error != MemoryError::PageFault)
        return 3;
    ram.write_u64(0, 1025);
    ram.write_u64(4096, 7);
    if (!read(4).ok())
        return 4;
    ram.write_u64(4096, 1024 + 7);
    if (read(0).error != MemoryError::PageFault)
        return 5;
    ram.write_u64(4096, 2049);
    ram.write_u64(8192, 3072 + 25);
    if (read(0).ok())
        return 6;
    c.reg[0x300] = status::sum | status::mxr;
    if (!read(0).ok() || mmu.read_u16(0, AccessType::Fetch).ok())
        return 7;
    c.mode = Mode::User;
    if (mmu.write_u8(0, 1) != MemoryError::PageFault)
        return 8;
    ram.write_u64(8192, 3072 + 23);
    if (mmu.write_u8(0, 99) != MemoryError::None || read(0).value != 99 ||
        (ram.read_u64(8192, AccessType::Load).value & 192) != 192)
        return 9;
    c.reg[0x302] = 1 << 12;
    c.reg[0x105] = 0x200;
    auto fault = h.step(mmu);
    if (!fault.trap || fault.trap->cause != ExceptionCode::InstructionPageFault)
        return 10;
    h.enter_trap(12, fault.trap->tval);
    if (h.pc() != 0x200 || c.reg[0x142] != 12)
        return 11;
    ram.write_u64(8192, 3072 + 27);
    ram.write_u16(12288, 1);
    if (!h.return_from_trap(false))
        return 12;
    retired = h.step(mmu).retired();
    if (!retired || h.pc() != 2)
        return 12;
    return 0;
}

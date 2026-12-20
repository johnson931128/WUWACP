#include "wuwacp/cpu/csr.hpp"

namespace wuwacp {

void CsrFile::reset() noexcept {
    mode = Mode::Machine;
    reg.fill(0);
    time = 0;
    mscratch_ = 0;
    mcycle_ = 0;
    minstret_ = 0;
    mcycle_written_ = false;
    minstret_written_ = false;
}

bool CsrFile::allowed(std::uint16_t a) const noexcept {
    if (a >= reg.size() || ((a >> 8) & 3u) > static_cast<unsigned>(mode))
        return false;
    if (mode != Mode::Machine && a == 0x180 && (reg[0x300] & status::tvm))
        return false;
    if (a >= 0xc00 && a <= 0xc02 && mode != Mode::Machine) {
        const auto bit = 1u << (a - 0xc00);
        return (reg[0x306] & bit) && (mode != Mode::User || (reg[0x106] & bit));
    }
    return true;
}

std::optional<std::uint64_t> CsrFile::read(std::uint16_t address) const noexcept {
    if (!allowed(address))
        return std::nullopt;
    switch (address) {
    case 0x100:
        return (reg[0x300] & status::supervisor) | (2ULL << 32);
    case 0x300:
        return reg[address] | (10ULL << 32);
    case 0x104:
    case 0x144:
        return reg[address + 0x200] & reg[0x303];
    case 0x180:
    case 0x105:
    case 0x106:
    case 0x140:
    case 0x141:
    case 0x142:
    case 0x143:
    case 0x302:
    case 0x303:
    case 0x304:
    case 0x305:
    case 0x306:
    case 0x341:
    case 0x342:
    case 0x343:
    case 0x344:
        return reg[address];
    case 0xc00:
        return mcycle_;
    case 0xc01:
        return time;
    case 0xc02:
        return minstret_;
    case csr_addr::kMisa:
        return kMisaRv64Imac;
    case csr_addr::kMscratch:
        return mscratch_;
    case csr_addr::kMcycle:
        return mcycle_;
    case csr_addr::kMinstret:
        return minstret_;
    case csr_addr::kMvendorid:
        return 0ULL;
    case csr_addr::kMarchid:
        return 0ULL;
    case csr_addr::kMimpid:
        return 0ULL;
    case csr_addr::kMhartid:
        return 0ULL;
    default:
        return std::nullopt;
    }
}

bool CsrFile::write(std::uint16_t address, std::uint64_t value) noexcept {
    if (!allowed(address) || is_read_only(address)) {
        return false;
    }

    switch (address) {
    case 0x100:
        reg[0x300] = (reg[0x300] & ~status::supervisor) | (value & status::supervisor);
        return true;
    case 0x300:
        if ((value & status::mpp) == (2u << 11))
            value &= ~status::mpp;
        reg[address] = value & status::machine;
        return true;
    case 0x104:
        reg[0x304] = (reg[0x304] & ~reg[0x303]) | (value & reg[0x303]);
        return true;
    case 0x144:
    case 0x344: {
        const auto mask = address == 0x144 ? reg[0x303] & 2 : status::supervisor_irqs;
        reg[0x344] = (reg[0x344] & ~mask) | (value & mask);
        return true;
    }
    case 0x180:
        if ((value >> 60) == 0) value = 0;
        else if ((value >> 60) != 8) return true;
        break;
    case 0x302:
        value &= 0xb3ff;
        break;
    case 0x303:
        value &= status::supervisor_irqs;
        break;
    case 0x304:
        value &= 0xaaa;
        break;
    case 0x106:
    case 0x306:
        value &= 7;
        break;
    case 0x105:
    case 0x305:
        value &= ~2ULL;
        break;
    case 0x141:
    case 0x341:
        value &= ~1ULL;
        break;
    case 0x140:
    case 0x142:
    case 0x143:
    case 0x342:
    case 0x343:
        break;
    case csr_addr::kMisa:
        // WARL: ISA extensions are fixed to RV64IMAC in Phase 1.
        return true;
    case csr_addr::kMscratch:
        mscratch_ = value;
        return true;
    case csr_addr::kMcycle:
        mcycle_ = value;
        mcycle_written_ = true;
        return true;
    case csr_addr::kMinstret:
        minstret_ = value;
        minstret_written_ = true;
        return true;
    default:
        return false;
    }
    reg[address] = value;
    return true;
}

void CsrFile::begin_instruction() noexcept {
    mcycle_written_ = false;
    minstret_written_ = false;
}

void CsrFile::on_instruction_retired() noexcept {
    if (!mcycle_written_) {
        ++mcycle_;
    }
    if (!minstret_written_) {
        ++minstret_;
    }
}

} // namespace wuwacp

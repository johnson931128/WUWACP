#include "wuwacp/cpu/csr.hpp"

namespace wuwacp {

void CsrFile::reset() noexcept {
    mode = Mode::Machine;
    pmp = {};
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
    if (mode != Mode::Machine && a == csr_addr::kSatp && (reg[csr_addr::kMstatus] & status::tvm))
        return false;
    if (a >= csr_addr::kCycle && a <= csr_addr::kInstret && mode != Mode::Machine) {
        const auto bit = 1u << (a - csr_addr::kCycle);
        return (reg[csr_addr::kMcounteren] & bit) &&
               (mode != Mode::User || (reg[csr_addr::kScounteren] & bit));
    }
    return true;
}

std::optional<std::uint64_t> CsrFile::read(std::uint16_t address) const noexcept {
    if (!allowed(address))
        return std::nullopt;
    if (pmp.implements(address)) return pmp.read(address);
    switch (address) {
    case csr_addr::kSstatus:
        return (reg[csr_addr::kMstatus] & status::supervisor) | (2ULL << 32);
    case csr_addr::kMstatus:
        return reg[address] | (10ULL << 32);
    case csr_addr::kSie:
    case csr_addr::kSip:
        return reg[address == csr_addr::kSie ? csr_addr::kMie : csr_addr::kMip] &
               reg[csr_addr::kMideleg];
    case csr_addr::kSatp:
    case csr_addr::kStvec:
    case csr_addr::kScounteren:
    case csr_addr::kSscratch:
    case csr_addr::kSepc:
    case csr_addr::kScause:
    case csr_addr::kStval:
    case csr_addr::kMedeleg:
    case csr_addr::kMideleg:
    case csr_addr::kMie:
    case csr_addr::kMtvec:
    case csr_addr::kMcounteren:
    case csr_addr::kMepc:
    case csr_addr::kMcause:
    case csr_addr::kMtval:
    case csr_addr::kMip:
        return reg[address];
    case csr_addr::kCycle:
        return mcycle_;
    case csr_addr::kTime:
        return time;
    case csr_addr::kInstret:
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

    if (pmp.implements(address)) {
        pmp.write(address, value);
        return true;
    }
    switch (address) {
    case csr_addr::kSstatus:
        reg[csr_addr::kMstatus] =
            (reg[csr_addr::kMstatus] & ~status::supervisor) | (value & status::supervisor);
        return true;
    case csr_addr::kMstatus:
        if ((value & status::mpp) == (2u << 11))
            value &= ~status::mpp;
        reg[address] = value & status::machine;
        return true;
    case csr_addr::kSie:
        reg[csr_addr::kMie] =
            (reg[csr_addr::kMie] & ~reg[csr_addr::kMideleg]) | (value & reg[csr_addr::kMideleg]);
        return true;
    case csr_addr::kSip:
    case csr_addr::kMip: {
        const auto mask =
            address == csr_addr::kSip ? reg[csr_addr::kMideleg] & 2 : status::supervisor_irqs;
        reg[csr_addr::kMip] = (reg[csr_addr::kMip] & ~mask) | (value & mask);
        return true;
    }
    case csr_addr::kSatp:
        if ((value >> 60) == 0)
            value = 0;
        else if ((value >> 60) != 8)
            return true;
        break;
    case csr_addr::kMedeleg:
        value &= 0xb3ff;
        break;
    case csr_addr::kMideleg:
        value &= status::supervisor_irqs;
        break;
    case csr_addr::kMie:
        value &= 0xaaa;
        break;
    case csr_addr::kScounteren:
    case csr_addr::kMcounteren:
        value &= 7;
        break;
    case csr_addr::kStvec:
    case csr_addr::kMtvec:
        value &= ~2ULL;
        break;
    case csr_addr::kSepc:
    case csr_addr::kMepc:
        value &= ~1ULL;
        break;
    case csr_addr::kSscratch:
    case csr_addr::kScause:
    case csr_addr::kStval:
    case csr_addr::kMcause:
    case csr_addr::kMtval:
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

#include "wuwacp/cpu/csr.hpp"

namespace wuwacp {

void CsrFile::reset() noexcept {
    mscratch_ = 0;
    mcycle_ = 0;
    minstret_ = 0;
    mcycle_written_ = false;
    minstret_written_ = false;
}

std::optional<std::uint64_t> CsrFile::read(
    std::uint16_t address
) const noexcept {
    switch (address) {
        case csr_addr::kMisa:      return kMisaRv64Imac;
        case csr_addr::kMscratch:  return mscratch_;
        case csr_addr::kMcycle:    return mcycle_;
        case csr_addr::kMinstret:  return minstret_;
        case csr_addr::kMvendorid: return 0ULL;
        case csr_addr::kMarchid:   return 0ULL;
        case csr_addr::kMimpid:    return 0ULL;
        case csr_addr::kMhartid:   return 0ULL;
        default:                   return std::nullopt;
    }
}

bool CsrFile::write(
    std::uint16_t address,
    std::uint64_t value
) noexcept {
    if (is_read_only(address)) {
        return false;
    }

    switch (address) {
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

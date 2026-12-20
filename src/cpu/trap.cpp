#include "wuwacp/cpu/hart.hpp"

namespace wuwacp {

unsigned Hart::pending_interrupt() const noexcept {
    const auto &c = csrs();
    const auto pending = c.reg[csr_addr::kMip] & c.reg[csr_addr::kMie];
    if (!pending)
        return 0;
    const auto s = c.reg[csr_addr::kMstatus];
    for (auto code : {11u, 3u, 7u, 9u, 1u, 5u}) {
        const auto bit = 1u << code;
        if (!(pending & bit))
            continue;
        if (c.reg[csr_addr::kMideleg] & bit) {
            if (c.mode == Mode::User || (c.mode == Mode::Supervisor && (s & status::sie)))
                return code;
        } else if (c.mode != Mode::Machine || (s & status::mie))
            return code;
    }
    return 0;
}

void Hart::enter_trap(std::uint64_t cause, std::uint64_t value) {
    waiting = false;
    auto &c = csrs();
    auto &s = c.reg[csr_addr::kMstatus];
    const bool interrupt = cause >> 63;
    const auto code = cause & ~(1ULL << 63);
    const bool delegated = c.mode != Mode::Machine && code < 64 &&
                           ((c.reg[interrupt ? csr_addr::kMideleg : csr_addr::kMedeleg] >> code) & 1);

    c.reg[delegated ? csr_addr::kSepc : csr_addr::kMepc] = pc() & ~1ULL;
    c.reg[delegated ? csr_addr::kScause : csr_addr::kMcause] = cause;
    c.reg[delegated ? csr_addr::kStval : csr_addr::kMtval] = value;
    if (delegated) {
        s = (s & ~(status::spie | status::sie | status::spp)) | ((s & status::sie) << 4) |
            (c.mode == Mode::Supervisor ? status::spp : 0);
        c.mode = Mode::Supervisor;
    } else {
        s = (s & ~(status::mpie | status::mie | status::mpp)) | ((s & status::mie) << 4) |
            (static_cast<unsigned>(c.mode) << 11);
        c.mode = Mode::Machine;
    }
    const auto vector = c.reg[delegated ? csr_addr::kStvec : csr_addr::kMtvec];
    set_pc((vector & ~3ULL) + (interrupt && (vector & 1) ? 4 * code : 0));
    clear_reservation();
}

bool Hart::return_from_trap(bool machine) {
    auto &c = csrs();
    auto &s = c.reg[csr_addr::kMstatus];
    if (machine) {
        if (c.mode != Mode::Machine)
            return false;
        c.mode = static_cast<Mode>((s & status::mpp) >> 11);
        s = (s & ~(status::mpp | status::mie)) | ((s & status::mpie) >> 4) | status::mpie;
    } else {
        if (c.mode == Mode::User || (c.mode == Mode::Supervisor && (s & status::tsr)))
            return false;
        c.mode = (s & status::spp) ? Mode::Supervisor : Mode::User;
        s = (s & ~(status::spp | status::sie)) | ((s & status::spie) >> 4) | status::spie;
    }
    if (c.mode != Mode::Machine)
        s &= ~status::mprv;
    set_pc(c.reg[machine ? csr_addr::kMepc : csr_addr::kSepc]);
    clear_reservation();
    return true;
}

} // namespace wuwacp

#pragma once

#include "wuwacp/cpu/pmp.hpp"
#include <array>
#include <cstdint>
#include <optional>

namespace wuwacp {

enum class Mode : unsigned { User = 0, Supervisor = 1, Machine = 3 };
namespace status {
constexpr unsigned sie = 2, mie = 8, spie = 32, mpie = 128, spp = 256, mpp = 3 << 11;
constexpr unsigned mprv = 1 << 17, sum = 1 << 18, mxr = 1 << 19;
constexpr unsigned tvm = 1 << 20, tw = 1 << 21, tsr = 1 << 22;
constexpr unsigned supervisor = sie | spie | spp | sum | mxr;
constexpr unsigned machine = supervisor | mie | mpie | mpp | mprv | tvm | tw | tsr;
constexpr unsigned supervisor_irqs = 0x222;
}
namespace csr_addr {

// RISC-V privileged architecture, supervisor and machine CSR maps.
constexpr std::uint16_t kSstatus = 0x100u;
constexpr std::uint16_t kSie = 0x104u;
constexpr std::uint16_t kStvec = 0x105u;
constexpr std::uint16_t kScounteren = 0x106u;
constexpr std::uint16_t kSscratch = 0x140u;
constexpr std::uint16_t kSepc = 0x141u;
constexpr std::uint16_t kScause = 0x142u;
constexpr std::uint16_t kStval = 0x143u;
constexpr std::uint16_t kSip = 0x144u;
constexpr std::uint16_t kSatp = 0x180u;
constexpr std::uint16_t kMstatus = 0x300u;
constexpr std::uint16_t kMedeleg = 0x302u;
constexpr std::uint16_t kMideleg = 0x303u;
constexpr std::uint16_t kMie = 0x304u;
constexpr std::uint16_t kMtvec = 0x305u;
constexpr std::uint16_t kMcounteren = 0x306u;
constexpr std::uint16_t kMepc = 0x341u;
constexpr std::uint16_t kMcause = 0x342u;
constexpr std::uint16_t kMtval = 0x343u;
constexpr std::uint16_t kMip = 0x344u;
constexpr std::uint16_t kCycle = 0xc00u;
constexpr std::uint16_t kTime = 0xc01u;
constexpr std::uint16_t kInstret = 0xc02u;

constexpr std::uint16_t kMisa      = 0x301u;
constexpr std::uint16_t kMscratch  = 0x340u;
constexpr std::uint16_t kMcycle    = 0xB00u;
constexpr std::uint16_t kMinstret  = 0xB02u;
constexpr std::uint16_t kMvendorid = 0xF11u;
constexpr std::uint16_t kMarchid   = 0xF12u;
constexpr std::uint16_t kMimpid    = 0xF13u;
constexpr std::uint16_t kMhartid   = 0xF14u;

} // namespace csr_addr

// RV64IMAC with supervisor and user modes.
constexpr std::uint64_t kMisaRv64Imac =
    (std::uint64_t{2} << 62) |
    (std::uint64_t{1} << 0) |
    (std::uint64_t{1} << 2) |
    (std::uint64_t{1} << 8) |
    (std::uint64_t{1} << 12) | (1u << 18) | (1u << 20); // S and U

class CsrFile {
public:
    Pmp pmp;
    Mode mode = Mode::Machine;
    // Architectural CSR numbers index the backing state. Guest accesses use read/write.
    std::array<std::uint64_t, 4096> reg{};
    std::uint64_t time = 0;
    bool allowed(std::uint16_t address) const noexcept;
    void reset() noexcept;

    // Per RISC-V Privileged Spec, csr[11:10] == 0b11 denotes read-only CSRs.
    [[nodiscard]] static constexpr bool is_read_only(
        std::uint16_t address
    ) noexcept {
        return ((address >> 10) & 0b11u) == 0b11u;
    }

    [[nodiscard]] std::optional<std::uint64_t> read(
        std::uint16_t address
    ) const noexcept;

    // Returns false if the CSR is unimplemented or read-only.
    [[nodiscard]] bool write(
        std::uint16_t address,
        std::uint64_t value
    ) noexcept;

    // Advances cycle/instret counters on retirement unless explicitly written
    // during the current instruction.
    void begin_instruction() noexcept;
    void on_instruction_retired() noexcept;

private:
    std::uint64_t mscratch_ = 0;
    std::uint64_t mcycle_ = 0;
    std::uint64_t minstret_ = 0;
    bool mcycle_written_ = false;
    bool minstret_written_ = false;
};

} // namespace wuwacp

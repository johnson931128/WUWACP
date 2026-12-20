#pragma once

#include "wuwacp/cpu/csr.hpp"
#include "wuwacp/cpu/decoder.hpp"
#include "wuwacp/cpu/exception.hpp"
#include "wuwacp/memory/memory_interface.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace wuwacp {

enum class StepStatus : std::uint8_t {
    Retired,
    Trap,
};

struct StepResult {
    StepStatus status = StepStatus::Retired;
    std::uint64_t instruction_pc = 0;
    std::uint32_t raw_instruction = 0;
    std::uint8_t instruction_length = 0;
    std::optional<DecodedInstruction> decoded{};
    std::optional<TrapInfo> trap{};

    [[nodiscard]] constexpr bool retired() const noexcept {
        return status == StepStatus::Retired;
    }
};

class Hart {
public:
    void reset(std::uint64_t reset_pc) noexcept;

    [[nodiscard]]
    std::uint64_t read_register(unsigned index) const;

    void write_register(
        unsigned index,
        std::uint64_t value
    );

    [[nodiscard]]
    std::uint64_t pc() const noexcept;

    bool waiting = false;
    [[nodiscard]] unsigned pending_interrupt() const noexcept;
    void enter_trap(std::uint64_t cause, std::uint64_t value);
    bool return_from_trap(bool machine);
    void set_pc(std::uint64_t next_pc) noexcept;

    // Single-hart LR/SC reservation set tracking.
    void set_reservation(std::uint64_t address) noexcept;

    [[nodiscard]]
    bool has_reservation(std::uint64_t address) const noexcept;

    void clear_reservation() noexcept;

    [[nodiscard]]
    CsrFile& csrs() noexcept;

    [[nodiscard]]
    const CsrFile& csrs() const noexcept;

    // Executes one fetch -> decode -> execute cycle against guest memory.
    // On any trap or fault, PC remains at the faulting instruction's PC.
    [[nodiscard]]
    StepResult step(MemoryInterface& memory);

private:
    std::array<std::uint64_t, 32> registers_{};
    std::uint64_t pc_ = 0;
    std::optional<std::uint64_t> reservation_address_{};
    CsrFile csrs_{};
};

} // namespace wuwacp

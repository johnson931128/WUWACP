#include "wuwacp/cpu/hart.hpp"

#include "wuwacp/cpu/executor.hpp"

namespace wuwacp {

namespace {

[[nodiscard]] ExceptionCode map_fetch_error(MemoryError error) noexcept {
    switch (error) {
        case MemoryError::Misaligned:
            return ExceptionCode::InstructionAddressMisaligned;
        case MemoryError::PageFault:
            return ExceptionCode::InstructionPageFault;
        case MemoryError::AccessFault:
        case MemoryError::None:
            return ExceptionCode::InstructionAccessFault;
    }
    return ExceptionCode::InstructionAccessFault;
}

[[nodiscard]] StepResult make_trap_result(
    std::uint64_t instruction_pc,
    std::uint32_t raw_instruction,
    std::uint8_t instruction_length,
    std::optional<DecodedInstruction> decoded,
    TrapInfo trap
) noexcept {
    StepResult result{};
    result.status = StepStatus::Trap;
    result.instruction_pc = instruction_pc;
    result.raw_instruction = raw_instruction;
    result.instruction_length = instruction_length;
    result.decoded = decoded;
    result.trap = trap;
    return result;
}

} // namespace

void Hart::reset(std::uint64_t reset_pc) noexcept {
    registers_.fill(0);
    pc_ = reset_pc;
    reservation_address_.reset();
    csrs_.reset();
    waiting = false;
}

std::uint64_t Hart::read_register(
    unsigned index
) const {
    return registers_.at(index);
}

void Hart::write_register(
    unsigned index,
    std::uint64_t value
) {
    if (index == 0) {
        return;
    }

    registers_.at(index) = value;
}

std::uint64_t Hart::pc() const noexcept {
    return pc_;
}

void Hart::set_pc(std::uint64_t next_pc) noexcept {
    pc_ = next_pc;
}

void Hart::set_reservation(std::uint64_t address) noexcept {
    reservation_address_ = address;
}

bool Hart::has_reservation(std::uint64_t address) const noexcept {
    return reservation_address_.has_value() &&
           *reservation_address_ == address;
}

void Hart::clear_reservation() noexcept {
    reservation_address_.reset();
}

CsrFile& Hart::csrs() noexcept {
    return csrs_;
}

const CsrFile& Hart::csrs() const noexcept {
    return csrs_;
}

StepResult Hart::step(MemoryInterface& memory) {
    const std::uint64_t fetch_pc = pc_;

    // With RVC (IALIGN = 16), instruction fetch requires 2-byte alignment.
    if ((fetch_pc & 1ULL) != 0) {
        clear_reservation();
        return make_trap_result(
            fetch_pc,
            0,
            0,
            std::nullopt,
            TrapInfo{ExceptionCode::InstructionAddressMisaligned, fetch_pc}
        );
    }

    // Two-stage fetch: always read the first 16-bit parcel before touching PC + 2
    // so a 16-bit instruction at the end of a page never triggers a spurious fault.
    const auto low_half = memory.read_u16(fetch_pc, AccessType::Fetch);
    if (!low_half.ok()) {
        clear_reservation();
        return make_trap_result(
            fetch_pc,
            0,
            0,
            std::nullopt,
            TrapInfo{map_fetch_error(low_half.error), fetch_pc}
        );
    }

    std::uint32_t raw = low_half.value;
    std::uint8_t length = 2;
    std::optional<DecodedInstruction> decoded{};

    if (is_compressed_instruction(low_half.value)) {
        decoded = decode_16(low_half.value);
    } else {
        const std::uint64_t high_addr = fetch_pc + 2ULL;
        const auto high_half = memory.read_u16(high_addr, AccessType::Fetch);
        if (!high_half.ok()) {
            clear_reservation();
            return make_trap_result(
                fetch_pc,
                0,
                0,
                std::nullopt,
                TrapInfo{map_fetch_error(high_half.error), high_addr}
            );
        }

        raw = static_cast<std::uint32_t>(low_half.value) |
              (static_cast<std::uint32_t>(high_half.value) << 16);
        length = 4;
        decoded = decode_32(raw);
    }

    if (!decoded.has_value()) {
        clear_reservation();
        return make_trap_result(
            fetch_pc,
            raw,
            length,
            std::nullopt,
            TrapInfo{ExceptionCode::IllegalInstruction, raw}
        );
    }

    csrs_.begin_instruction();
    if (const auto trap = execute_instruction(*this, memory, *decoded);
        trap.has_value()) {
        clear_reservation();
        return make_trap_result(fetch_pc, raw, length, decoded, *trap);
    }

    csrs_.on_instruction_retired();
    StepResult result{};
    result.status = StepStatus::Retired;
    result.instruction_pc = fetch_pc;
    result.raw_instruction = raw;
    result.instruction_length = length;
    result.decoded = decoded;
    return result;
}

} // namespace wuwacp

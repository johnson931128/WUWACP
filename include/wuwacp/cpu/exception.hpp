#pragma once

#include <cstdint>
#include <string_view>

namespace wuwacp {

// Synchronous exception codes from RISC-V Privileged Spec (mcause / scause, interrupt bit = 0).
enum class ExceptionCode : std::uint64_t {
    InstructionAddressMisaligned = 0,
    InstructionAccessFault       = 1,
    IllegalInstruction           = 2,
    Breakpoint                   = 3,
    LoadAddressMisaligned        = 4,
    LoadAccessFault              = 5,
    StoreAmoAddressMisaligned    = 6,
    StoreAmoAccessFault          = 7,
    EnvironmentCallFromUMode     = 8,
    EnvironmentCallFromSMode     = 9,
    EnvironmentCallFromMMode     = 11,
    InstructionPageFault         = 12,
    LoadPageFault                = 13,
    StoreAmoPageFault            = 15,
};

struct TrapInfo {
    ExceptionCode cause = ExceptionCode::IllegalInstruction;
    // Faulting address, instruction bits, or 0 depending on cause (spec mtval / stval).
    std::uint64_t tval = 0;
};

[[nodiscard]] constexpr std::string_view exception_name(
    ExceptionCode cause
) noexcept {
    switch (cause) {
        case ExceptionCode::InstructionAddressMisaligned:
            return "instruction-address-misaligned";
        case ExceptionCode::InstructionAccessFault:
            return "instruction-access-fault";
        case ExceptionCode::IllegalInstruction:
            return "illegal-instruction";
        case ExceptionCode::Breakpoint:
            return "breakpoint";
        case ExceptionCode::LoadAddressMisaligned:
            return "load-address-misaligned";
        case ExceptionCode::LoadAccessFault:
            return "load-access-fault";
        case ExceptionCode::StoreAmoAddressMisaligned:
            return "store-amo-address-misaligned";
        case ExceptionCode::StoreAmoAccessFault:
            return "store-amo-access-fault";
        case ExceptionCode::EnvironmentCallFromUMode:
            return "ecall-u";
        case ExceptionCode::EnvironmentCallFromSMode:
            return "ecall-s";
        case ExceptionCode::EnvironmentCallFromMMode:
            return "ecall-m";
        case ExceptionCode::InstructionPageFault:
            return "instruction-page-fault";
        case ExceptionCode::LoadPageFault:
            return "load-page-fault";
        case ExceptionCode::StoreAmoPageFault:
            return "store-amo-page-fault";
    }
    return "unknown-exception";
}

} // namespace wuwacp

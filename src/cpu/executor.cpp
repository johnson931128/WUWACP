#include "wuwacp/cpu/executor.hpp"

#include "wuwacp/cpu/hart.hpp"

#include <cstdint>
#include <limits>
#include <optional>

namespace wuwacp {

namespace {

constexpr std::uint64_t kShiftMask64 = 0x3FULL;
constexpr std::uint32_t kShiftMask32 = 0x1Fu;

[[nodiscard]] constexpr std::uint64_t sign_extend_32(
    std::uint32_t value
) noexcept {
    return static_cast<std::uint64_t>(
        static_cast<std::int64_t>(static_cast<std::int32_t>(value))
    );
}

[[nodiscard]] constexpr std::uint64_t sign_extend_16(
    std::uint16_t value
) noexcept {
    return static_cast<std::uint64_t>(
        static_cast<std::int64_t>(static_cast<std::int16_t>(value))
    );
}

[[nodiscard]] constexpr std::uint64_t sign_extend_8(
    std::uint8_t value
) noexcept {
    return static_cast<std::uint64_t>(
        static_cast<std::int64_t>(static_cast<std::int8_t>(value))
    );
}

struct Uint128 {
    std::uint64_t lo = 0;
    std::uint64_t hi = 0;
};

// Portable 64x64 -> 128-bit unsigned multiplication without compiler extensions.
[[nodiscard]] constexpr Uint128 mul_u64_full(
    std::uint64_t a,
    std::uint64_t b
) noexcept {
    constexpr std::uint64_t kLow32Mask = 0xFFFFFFFFULL;
    const std::uint64_t a_lo = a & kLow32Mask;
    const std::uint64_t a_hi = a >> 32;
    const std::uint64_t b_lo = b & kLow32Mask;
    const std::uint64_t b_hi = b >> 32;

    const std::uint64_t p0 = a_lo * b_lo;
    const std::uint64_t p1 = a_lo * b_hi;
    const std::uint64_t p2 = a_hi * b_lo;
    const std::uint64_t p3 = a_hi * b_hi;

    const std::uint64_t mid = (p0 >> 32) + (p1 & kLow32Mask) + (p2 & kLow32Mask);
    const std::uint64_t lo = (p0 & kLow32Mask) | (mid << 32);
    const std::uint64_t hi = p3 + (p1 >> 32) + (p2 >> 32) + (mid >> 32);
    return Uint128{lo, hi};
}

[[nodiscard]] constexpr std::uint64_t mulh_s64(
    std::int64_t a,
    std::int64_t b
) noexcept {
    const std::uint64_t ua = static_cast<std::uint64_t>(a);
    const std::uint64_t ub = static_cast<std::uint64_t>(b);
    std::uint64_t hi = mul_u64_full(ua, ub).hi;
    if (a < 0) {
        hi -= ub;
    }
    if (b < 0) {
        hi -= ua;
    }
    return hi;
}

[[nodiscard]] constexpr std::uint64_t mulhsu_64(
    std::int64_t a,
    std::uint64_t b
) noexcept {
    const std::uint64_t ua = static_cast<std::uint64_t>(a);
    std::uint64_t hi = mul_u64_full(ua, b).hi;
    if (a < 0) {
        hi -= b;
    }
    return hi;
}

// RISC-V M-extension division/remainder corner cases (Unprivileged Spec Table 7.1):
// divide by zero and INT_MIN / -1 never trap.
[[nodiscard]] constexpr std::uint64_t div_s64(
    std::uint64_t lhs,
    std::uint64_t rhs
) noexcept {
    const auto a = static_cast<std::int64_t>(lhs);
    const auto b = static_cast<std::int64_t>(rhs);
    if (b == 0) {
        return ~0ULL;
    }
    if (a == std::numeric_limits<std::int64_t>::min() && b == -1) {
        return lhs;
    }
    return static_cast<std::uint64_t>(a / b);
}

[[nodiscard]] constexpr std::uint64_t div_u64(
    std::uint64_t lhs,
    std::uint64_t rhs
) noexcept {
    if (rhs == 0) {
        return ~0ULL;
    }
    return lhs / rhs;
}

[[nodiscard]] constexpr std::uint64_t rem_s64(
    std::uint64_t lhs,
    std::uint64_t rhs
) noexcept {
    const auto a = static_cast<std::int64_t>(lhs);
    const auto b = static_cast<std::int64_t>(rhs);
    if (b == 0) {
        return lhs;
    }
    if (a == std::numeric_limits<std::int64_t>::min() && b == -1) {
        return 0ULL;
    }
    return static_cast<std::uint64_t>(a % b);
}

[[nodiscard]] constexpr std::uint64_t rem_u64(
    std::uint64_t lhs,
    std::uint64_t rhs
) noexcept {
    if (rhs == 0) {
        return lhs;
    }
    return lhs % rhs;
}

[[nodiscard]] constexpr std::uint64_t div_s32(
    std::uint64_t lhs,
    std::uint64_t rhs
) noexcept {
    const auto a = static_cast<std::int32_t>(static_cast<std::uint32_t>(lhs));
    const auto b = static_cast<std::int32_t>(static_cast<std::uint32_t>(rhs));
    if (b == 0) {
        return ~0ULL;
    }
    if (a == std::numeric_limits<std::int32_t>::min() && b == -1) {
        return sign_extend_32(static_cast<std::uint32_t>(a));
    }
    return sign_extend_32(static_cast<std::uint32_t>(a / b));
}

[[nodiscard]] constexpr std::uint64_t div_u32(
    std::uint64_t lhs,
    std::uint64_t rhs
) noexcept {
    const auto a = static_cast<std::uint32_t>(lhs);
    const auto b = static_cast<std::uint32_t>(rhs);
    if (b == 0) {
        return ~0ULL;
    }
    return sign_extend_32(a / b);
}

[[nodiscard]] constexpr std::uint64_t rem_s32(
    std::uint64_t lhs,
    std::uint64_t rhs
) noexcept {
    const auto a = static_cast<std::int32_t>(static_cast<std::uint32_t>(lhs));
    const auto b = static_cast<std::int32_t>(static_cast<std::uint32_t>(rhs));
    if (b == 0) {
        return sign_extend_32(static_cast<std::uint32_t>(a));
    }
    if (a == std::numeric_limits<std::int32_t>::min() && b == -1) {
        return 0ULL;
    }
    return sign_extend_32(static_cast<std::uint32_t>(a % b));
}

[[nodiscard]] constexpr std::uint64_t rem_u32(
    std::uint64_t lhs,
    std::uint64_t rhs
) noexcept {
    const auto a = static_cast<std::uint32_t>(lhs);
    const auto b = static_cast<std::uint32_t>(rhs);
    if (b == 0) {
        return sign_extend_32(a);
    }
    return sign_extend_32(a % b);
}

[[nodiscard]] ExceptionCode map_load_error(MemoryError error) noexcept {
    switch (error) {
        case MemoryError::Misaligned:
            return ExceptionCode::LoadAddressMisaligned;
        case MemoryError::PageFault:
            return ExceptionCode::LoadPageFault;
        case MemoryError::AccessFault:
        case MemoryError::None:
            return ExceptionCode::LoadAccessFault;
    }
    return ExceptionCode::LoadAccessFault;
}

[[nodiscard]] ExceptionCode map_store_error(MemoryError error) noexcept {
    switch (error) {
        case MemoryError::Misaligned:
            return ExceptionCode::StoreAmoAddressMisaligned;
        case MemoryError::PageFault:
            return ExceptionCode::StoreAmoPageFault;
        case MemoryError::AccessFault:
        case MemoryError::None:
            return ExceptionCode::StoreAmoAccessFault;
    }
    return ExceptionCode::StoreAmoAccessFault;
}

[[nodiscard]] std::optional<TrapInfo> execute_branch(
    Hart& hart,
    const DecodedInstruction& inst,
    bool condition
) noexcept {
    const std::uint64_t pc = hart.pc();
    if (!condition) {
        hart.set_pc(pc + inst.length);
        return std::nullopt;
    }

    const std::uint64_t target = pc + static_cast<std::uint64_t>(inst.imm);
    if ((target & 1ULL) != 0) {
        return TrapInfo{ExceptionCode::InstructionAddressMisaligned, target};
    }

    hart.set_pc(target);
    return std::nullopt;
}

// Atomic operations require natural alignment (4 bytes for .W, 8 bytes for .D)
// and report any read/write fault as a Store/AMO exception per RISC-V spec.
template <typename OpFn>
[[nodiscard]] std::optional<TrapInfo> execute_amo_w(
    Hart& hart,
    MemoryInterface& memory,
    const DecodedInstruction& inst,
    OpFn&& op
) {
    const std::uint64_t addr = hart.read_register(inst.rs1);
    if ((addr & 3ULL) != 0) {
        return TrapInfo{ExceptionCode::StoreAmoAddressMisaligned, addr};
    }

    const auto loaded = memory.read_u32(addr, AccessType::Store);
    if (!loaded.ok()) {
        return TrapInfo{map_store_error(loaded.error), addr};
    }

    const auto rhs = static_cast<std::uint32_t>(hart.read_register(inst.rs2));
    const std::uint32_t updated = op(loaded.value, rhs);
    const auto err = memory.write_u32(addr, updated);
    if (err != MemoryError::None) {
        return TrapInfo{map_store_error(err), addr};
    }

    hart.write_register(inst.rd, sign_extend_32(loaded.value));
    hart.set_pc(hart.pc() + inst.length);
    return std::nullopt;
}

template <typename OpFn>
[[nodiscard]] std::optional<TrapInfo> execute_amo_d(
    Hart& hart,
    MemoryInterface& memory,
    const DecodedInstruction& inst,
    OpFn&& op
) {
    const std::uint64_t addr = hart.read_register(inst.rs1);
    if ((addr & 7ULL) != 0) {
        return TrapInfo{ExceptionCode::StoreAmoAddressMisaligned, addr};
    }

    const auto loaded = memory.read_u64(addr, AccessType::Store);
    if (!loaded.ok()) {
        return TrapInfo{map_store_error(loaded.error), addr};
    }

    const std::uint64_t rhs = hart.read_register(inst.rs2);
    const std::uint64_t updated = op(loaded.value, rhs);
    const auto err = memory.write_u64(addr, updated);
    if (err != MemoryError::None) {
        return TrapInfo{map_store_error(err), addr};
    }

    hart.write_register(inst.rd, loaded.value);
    hart.set_pc(hart.pc() + inst.length);
    return std::nullopt;
}

[[nodiscard]] std::optional<TrapInfo> execute_csrrw(
    Hart& hart,
    const DecodedInstruction& inst,
    std::uint64_t write_value
) {
    // Per Zicsr spec, CSRRW/CSRRWI must NOT read the CSR when rd == x0.
    std::uint64_t old_value = 0;
    if (inst.rd != 0) {
        const auto read_val = hart.csrs().read(inst.csr);
        if (!read_val.has_value()) {
            return TrapInfo{ExceptionCode::IllegalInstruction, inst.raw};
        }
        old_value = *read_val;
    }

    if (!hart.csrs().write(inst.csr, write_value)) {
        return TrapInfo{ExceptionCode::IllegalInstruction, inst.raw};
    }

    hart.write_register(inst.rd, old_value);
    hart.set_pc(hart.pc() + inst.length);
    return std::nullopt;
}

[[nodiscard]] std::optional<TrapInfo> execute_csrrsc(
    Hart& hart,
    const DecodedInstruction& inst,
    std::uint64_t mask,
    bool should_write,
    bool is_set
) {
    // Per Zicsr spec, CSRRS/CSRRC/CSRRSI/CSRRCI always read the CSR, and only
    // attempt a write when rs1 != x0 (or uimm != 0 for immediate forms).
    const auto read_val = hart.csrs().read(inst.csr);
    if (!read_val.has_value()) {
        return TrapInfo{ExceptionCode::IllegalInstruction, inst.raw};
    }

    if (should_write) {
        const std::uint64_t updated = is_set ? (*read_val | mask) : (*read_val & ~mask);
        if (!hart.csrs().write(inst.csr, updated)) {
            return TrapInfo{ExceptionCode::IllegalInstruction, inst.raw};
        }
    }

    hart.write_register(inst.rd, *read_val);
    hart.set_pc(hart.pc() + inst.length);
    return std::nullopt;
}

} // namespace

std::optional<TrapInfo> execute_instruction(
    Hart& hart,
    MemoryInterface& memory,
    const DecodedInstruction& inst
) {
    const std::uint64_t pc = hart.pc();
    const std::uint64_t next_pc = pc + inst.length;
    const std::uint64_t rs1_val = hart.read_register(inst.rs1);
    const std::uint64_t rs2_val = hart.read_register(inst.rs2);
    const std::uint64_t imm_u = static_cast<std::uint64_t>(inst.imm);

    switch (inst.opcode) {
        // Upper immediate and unconditional jumps
        case Opcode::Lui:
            hart.write_register(inst.rd, imm_u);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Auipc:
            hart.write_register(inst.rd, pc + imm_u);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Jal: {
            const std::uint64_t target = pc + imm_u;
            if ((target & 1ULL) != 0) {
                return TrapInfo{ExceptionCode::InstructionAddressMisaligned, target};
            }
            hart.write_register(inst.rd, next_pc);
            hart.set_pc(target);
            return std::nullopt;
        }

        case Opcode::Jalr: {
            // Read rs1 before writing rd (important when rd == rs1), and clear bit 0 per spec.
            const std::uint64_t target = (rs1_val + imm_u) & ~1ULL;
            hart.write_register(inst.rd, next_pc);
            hart.set_pc(target);
            return std::nullopt;
        }

        // Conditional branches
        case Opcode::Beq:
            return execute_branch(hart, inst, rs1_val == rs2_val);
        case Opcode::Bne:
            return execute_branch(hart, inst, rs1_val != rs2_val);
        case Opcode::Blt:
            return execute_branch(
                hart,
                inst,
                static_cast<std::int64_t>(rs1_val) < static_cast<std::int64_t>(rs2_val)
            );
        case Opcode::Bge:
            return execute_branch(
                hart,
                inst,
                static_cast<std::int64_t>(rs1_val) >= static_cast<std::int64_t>(rs2_val)
            );
        case Opcode::Bltu:
            return execute_branch(hart, inst, rs1_val < rs2_val);
        case Opcode::Bgeu:
            return execute_branch(hart, inst, rs1_val >= rs2_val);

        // Loads
        case Opcode::Lb: {
            const std::uint64_t addr = rs1_val + imm_u;
            const auto res = memory.read_u8(addr, AccessType::Load);
            if (!res.ok()) {
                return TrapInfo{map_load_error(res.error), addr};
            }
            hart.write_register(inst.rd, sign_extend_8(res.value));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Lh: {
            const std::uint64_t addr = rs1_val + imm_u;
            const auto res = memory.read_u16(addr, AccessType::Load);
            if (!res.ok()) {
                return TrapInfo{map_load_error(res.error), addr};
            }
            hart.write_register(inst.rd, sign_extend_16(res.value));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Lw: {
            const std::uint64_t addr = rs1_val + imm_u;
            const auto res = memory.read_u32(addr, AccessType::Load);
            if (!res.ok()) {
                return TrapInfo{map_load_error(res.error), addr};
            }
            hart.write_register(inst.rd, sign_extend_32(res.value));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Ld: {
            const std::uint64_t addr = rs1_val + imm_u;
            const auto res = memory.read_u64(addr, AccessType::Load);
            if (!res.ok()) {
                return TrapInfo{map_load_error(res.error), addr};
            }
            hart.write_register(inst.rd, res.value);
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Lbu: {
            const std::uint64_t addr = rs1_val + imm_u;
            const auto res = memory.read_u8(addr, AccessType::Load);
            if (!res.ok()) {
                return TrapInfo{map_load_error(res.error), addr};
            }
            hart.write_register(inst.rd, res.value);
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Lhu: {
            const std::uint64_t addr = rs1_val + imm_u;
            const auto res = memory.read_u16(addr, AccessType::Load);
            if (!res.ok()) {
                return TrapInfo{map_load_error(res.error), addr};
            }
            hart.write_register(inst.rd, res.value);
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Lwu: {
            const std::uint64_t addr = rs1_val + imm_u;
            const auto res = memory.read_u32(addr, AccessType::Load);
            if (!res.ok()) {
                return TrapInfo{map_load_error(res.error), addr};
            }
            hart.write_register(inst.rd, res.value);
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        // Stores
        case Opcode::Sb: {
            const std::uint64_t addr = rs1_val + imm_u;
            const auto err = memory.write_u8(addr, static_cast<std::uint8_t>(rs2_val));
            if (err != MemoryError::None) {
                return TrapInfo{map_store_error(err), addr};
            }
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Sh: {
            const std::uint64_t addr = rs1_val + imm_u;
            const auto err = memory.write_u16(addr, static_cast<std::uint16_t>(rs2_val));
            if (err != MemoryError::None) {
                return TrapInfo{map_store_error(err), addr};
            }
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Sw: {
            const std::uint64_t addr = rs1_val + imm_u;
            const auto err = memory.write_u32(addr, static_cast<std::uint32_t>(rs2_val));
            if (err != MemoryError::None) {
                return TrapInfo{map_store_error(err), addr};
            }
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Sd: {
            const std::uint64_t addr = rs1_val + imm_u;
            const auto err = memory.write_u64(addr, rs2_val);
            if (err != MemoryError::None) {
                return TrapInfo{map_store_error(err), addr};
            }
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        // 64-bit register-immediate arithmetic and shifts
        case Opcode::Addi:
            hart.write_register(inst.rd, rs1_val + imm_u);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Slti:
            hart.write_register(
                inst.rd,
                static_cast<std::int64_t>(rs1_val) < inst.imm ? 1ULL : 0ULL
            );
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Sltiu:
            hart.write_register(inst.rd, rs1_val < imm_u ? 1ULL : 0ULL);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Xori:
            hart.write_register(inst.rd, rs1_val ^ imm_u);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Ori:
            hart.write_register(inst.rd, rs1_val | imm_u);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Andi:
            hart.write_register(inst.rd, rs1_val & imm_u);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Slli:
            hart.write_register(inst.rd, rs1_val << (imm_u & kShiftMask64));
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Srli:
            hart.write_register(inst.rd, rs1_val >> (imm_u & kShiftMask64));
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Srai: {
            const auto shamt = static_cast<unsigned>(imm_u & kShiftMask64);
            const auto shifted = static_cast<std::int64_t>(rs1_val) >> shamt;
            hart.write_register(inst.rd, static_cast<std::uint64_t>(shifted));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        // 64-bit register-register arithmetic and shifts
        case Opcode::Add:
            hart.write_register(inst.rd, rs1_val + rs2_val);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Sub:
            hart.write_register(inst.rd, rs1_val - rs2_val);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Sll:
            hart.write_register(inst.rd, rs1_val << (rs2_val & kShiftMask64));
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Slt:
            hart.write_register(
                inst.rd,
                static_cast<std::int64_t>(rs1_val) < static_cast<std::int64_t>(rs2_val)
                    ? 1ULL
                    : 0ULL
            );
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Sltu:
            hart.write_register(inst.rd, rs1_val < rs2_val ? 1ULL : 0ULL);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Xor:
            hart.write_register(inst.rd, rs1_val ^ rs2_val);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Srl:
            hart.write_register(inst.rd, rs1_val >> (rs2_val & kShiftMask64));
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Sra: {
            const auto shamt = static_cast<unsigned>(rs2_val & kShiftMask64);
            const auto shifted = static_cast<std::int64_t>(rs1_val) >> shamt;
            hart.write_register(inst.rd, static_cast<std::uint64_t>(shifted));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Or:
            hart.write_register(inst.rd, rs1_val | rs2_val);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::And:
            hart.write_register(inst.rd, rs1_val & rs2_val);
            hart.set_pc(next_pc);
            return std::nullopt;

        // 32-bit word arithmetic and shifts (sign-extended to 64-bit)
        case Opcode::Addiw: {
            const std::uint32_t res =
                static_cast<std::uint32_t>(rs1_val) +
                static_cast<std::uint32_t>(imm_u);
            hart.write_register(inst.rd, sign_extend_32(res));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Slliw: {
            const std::uint32_t res =
                static_cast<std::uint32_t>(rs1_val) <<
                (static_cast<std::uint32_t>(imm_u) & kShiftMask32);
            hart.write_register(inst.rd, sign_extend_32(res));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Srliw: {
            const std::uint32_t res =
                static_cast<std::uint32_t>(rs1_val) >>
                (static_cast<std::uint32_t>(imm_u) & kShiftMask32);
            hart.write_register(inst.rd, sign_extend_32(res));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Sraiw: {
            const auto shamt = static_cast<unsigned>(imm_u & kShiftMask32);
            const auto shifted =
                static_cast<std::int32_t>(static_cast<std::uint32_t>(rs1_val)) >> shamt;
            hart.write_register(
                inst.rd,
                sign_extend_32(static_cast<std::uint32_t>(shifted))
            );
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Addw: {
            const std::uint32_t res =
                static_cast<std::uint32_t>(rs1_val) +
                static_cast<std::uint32_t>(rs2_val);
            hart.write_register(inst.rd, sign_extend_32(res));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Subw: {
            const std::uint32_t res =
                static_cast<std::uint32_t>(rs1_val) -
                static_cast<std::uint32_t>(rs2_val);
            hart.write_register(inst.rd, sign_extend_32(res));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Sllw: {
            const std::uint32_t res =
                static_cast<std::uint32_t>(rs1_val) <<
                (static_cast<std::uint32_t>(rs2_val) & kShiftMask32);
            hart.write_register(inst.rd, sign_extend_32(res));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Srlw: {
            const std::uint32_t res =
                static_cast<std::uint32_t>(rs1_val) >>
                (static_cast<std::uint32_t>(rs2_val) & kShiftMask32);
            hart.write_register(inst.rd, sign_extend_32(res));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Sraw: {
            const auto shamt = static_cast<unsigned>(rs2_val & kShiftMask32);
            const auto shifted =
                static_cast<std::int32_t>(static_cast<std::uint32_t>(rs1_val)) >> shamt;
            hart.write_register(
                inst.rd,
                sign_extend_32(static_cast<std::uint32_t>(shifted))
            );
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        // M extension — 64-bit multiply / divide
        case Opcode::Mul:
            hart.write_register(inst.rd, rs1_val * rs2_val);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Mulh:
            hart.write_register(
                inst.rd,
                mulh_s64(
                    static_cast<std::int64_t>(rs1_val),
                    static_cast<std::int64_t>(rs2_val)
                )
            );
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Mulhsu:
            hart.write_register(
                inst.rd,
                mulhsu_64(static_cast<std::int64_t>(rs1_val), rs2_val)
            );
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Mulhu:
            hart.write_register(inst.rd, mul_u64_full(rs1_val, rs2_val).hi);
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Div:
            hart.write_register(inst.rd, div_s64(rs1_val, rs2_val));
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Divu:
            hart.write_register(inst.rd, div_u64(rs1_val, rs2_val));
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Rem:
            hart.write_register(inst.rd, rem_s64(rs1_val, rs2_val));
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Remu:
            hart.write_register(inst.rd, rem_u64(rs1_val, rs2_val));
            hart.set_pc(next_pc);
            return std::nullopt;

        // M extension — 32-bit word multiply / divide
        case Opcode::Mulw: {
            const std::uint32_t res =
                static_cast<std::uint32_t>(rs1_val) *
                static_cast<std::uint32_t>(rs2_val);
            hart.write_register(inst.rd, sign_extend_32(res));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::Divw:
            hart.write_register(inst.rd, div_s32(rs1_val, rs2_val));
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Divuw:
            hart.write_register(inst.rd, div_u32(rs1_val, rs2_val));
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Remw:
            hart.write_register(inst.rd, rem_s32(rs1_val, rs2_val));
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Remuw:
            hart.write_register(inst.rd, rem_u32(rs1_val, rs2_val));
            hart.set_pc(next_pc);
            return std::nullopt;

        // A extension — 32-bit word atomics (single-Hart)
        case Opcode::LrW: {
            if ((rs1_val & 3ULL) != 0) {
                return TrapInfo{ExceptionCode::LoadAddressMisaligned, rs1_val};
            }
            const auto res = memory.read_u32(rs1_val, AccessType::Load);
            if (!res.ok()) {
                return TrapInfo{map_load_error(res.error), rs1_val};
            }
            hart.set_reservation(rs1_val);
            hart.write_register(inst.rd, sign_extend_32(res.value));
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::ScW: {
            if ((rs1_val & 3ULL) != 0) {
                return TrapInfo{ExceptionCode::StoreAmoAddressMisaligned, rs1_val};
            }
            const bool reserved = hart.has_reservation(rs1_val);
            hart.clear_reservation();
            if (reserved) {
                const auto err =
                    memory.write_u32(rs1_val, static_cast<std::uint32_t>(rs2_val));
                if (err != MemoryError::None) {
                    return TrapInfo{map_store_error(err), rs1_val};
                }
                hart.write_register(inst.rd, 0ULL);
            } else {
                hart.write_register(inst.rd, 1ULL);
            }
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::AmoSwapW:
            return execute_amo_w(hart, memory, inst, [](std::uint32_t, std::uint32_t rhs) {
                return rhs;
            });
        case Opcode::AmoAddW:
            return execute_amo_w(hart, memory, inst, [](std::uint32_t lhs, std::uint32_t rhs) {
                return lhs + rhs;
            });
        case Opcode::AmoXorW:
            return execute_amo_w(hart, memory, inst, [](std::uint32_t lhs, std::uint32_t rhs) {
                return lhs ^ rhs;
            });
        case Opcode::AmoAndW:
            return execute_amo_w(hart, memory, inst, [](std::uint32_t lhs, std::uint32_t rhs) {
                return lhs & rhs;
            });
        case Opcode::AmoOrW:
            return execute_amo_w(hart, memory, inst, [](std::uint32_t lhs, std::uint32_t rhs) {
                return lhs | rhs;
            });
        case Opcode::AmoMinW:
            return execute_amo_w(hart, memory, inst, [](std::uint32_t lhs, std::uint32_t rhs) {
                return static_cast<std::int32_t>(lhs) < static_cast<std::int32_t>(rhs)
                    ? lhs
                    : rhs;
            });
        case Opcode::AmoMaxW:
            return execute_amo_w(hart, memory, inst, [](std::uint32_t lhs, std::uint32_t rhs) {
                return static_cast<std::int32_t>(lhs) > static_cast<std::int32_t>(rhs)
                    ? lhs
                    : rhs;
            });
        case Opcode::AmoMinuW:
            return execute_amo_w(hart, memory, inst, [](std::uint32_t lhs, std::uint32_t rhs) {
                return lhs < rhs ? lhs : rhs;
            });
        case Opcode::AmoMaxuW:
            return execute_amo_w(hart, memory, inst, [](std::uint32_t lhs, std::uint32_t rhs) {
                return lhs > rhs ? lhs : rhs;
            });

        // A extension — 64-bit doubleword atomics (single-Hart)
        case Opcode::LrD: {
            if ((rs1_val & 7ULL) != 0) {
                return TrapInfo{ExceptionCode::LoadAddressMisaligned, rs1_val};
            }
            const auto res = memory.read_u64(rs1_val, AccessType::Load);
            if (!res.ok()) {
                return TrapInfo{map_load_error(res.error), rs1_val};
            }
            hart.set_reservation(rs1_val);
            hart.write_register(inst.rd, res.value);
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::ScD: {
            if ((rs1_val & 7ULL) != 0) {
                return TrapInfo{ExceptionCode::StoreAmoAddressMisaligned, rs1_val};
            }
            const bool reserved = hart.has_reservation(rs1_val);
            hart.clear_reservation();
            if (reserved) {
                const auto err = memory.write_u64(rs1_val, rs2_val);
                if (err != MemoryError::None) {
                    return TrapInfo{map_store_error(err), rs1_val};
                }
                hart.write_register(inst.rd, 0ULL);
            } else {
                hart.write_register(inst.rd, 1ULL);
            }
            hart.set_pc(next_pc);
            return std::nullopt;
        }

        case Opcode::AmoSwapD:
            return execute_amo_d(hart, memory, inst, [](std::uint64_t, std::uint64_t rhs) {
                return rhs;
            });
        case Opcode::AmoAddD:
            return execute_amo_d(hart, memory, inst, [](std::uint64_t lhs, std::uint64_t rhs) {
                return lhs + rhs;
            });
        case Opcode::AmoXorD:
            return execute_amo_d(hart, memory, inst, [](std::uint64_t lhs, std::uint64_t rhs) {
                return lhs ^ rhs;
            });
        case Opcode::AmoAndD:
            return execute_amo_d(hart, memory, inst, [](std::uint64_t lhs, std::uint64_t rhs) {
                return lhs & rhs;
            });
        case Opcode::AmoOrD:
            return execute_amo_d(hart, memory, inst, [](std::uint64_t lhs, std::uint64_t rhs) {
                return lhs | rhs;
            });
        case Opcode::AmoMinD:
            return execute_amo_d(hart, memory, inst, [](std::uint64_t lhs, std::uint64_t rhs) {
                return static_cast<std::int64_t>(lhs) < static_cast<std::int64_t>(rhs)
                    ? lhs
                    : rhs;
            });
        case Opcode::AmoMaxD:
            return execute_amo_d(hart, memory, inst, [](std::uint64_t lhs, std::uint64_t rhs) {
                return static_cast<std::int64_t>(lhs) > static_cast<std::int64_t>(rhs)
                    ? lhs
                    : rhs;
            });
        case Opcode::AmoMinuD:
            return execute_amo_d(hart, memory, inst, [](std::uint64_t lhs, std::uint64_t rhs) {
                return lhs < rhs ? lhs : rhs;
            });
        case Opcode::AmoMaxuD:
            return execute_amo_d(hart, memory, inst, [](std::uint64_t lhs, std::uint64_t rhs) {
                return lhs > rhs ? lhs : rhs;
            });

        // Zicsr — Control and status register instructions
        case Opcode::Csrrw:
            return execute_csrrw(hart, inst, rs1_val);
        case Opcode::Csrrs:
            return execute_csrrsc(hart, inst, rs1_val, inst.rs1 != 0, /*is_set=*/true);
        case Opcode::Csrrc:
            return execute_csrrsc(hart, inst, rs1_val, inst.rs1 != 0, /*is_set=*/false);
        case Opcode::Csrrwi:
            return execute_csrrw(hart, inst, imm_u);
        case Opcode::Csrrsi:
            return execute_csrrsc(hart, inst, imm_u, imm_u != 0, /*is_set=*/true);
        case Opcode::Csrrci:
            return execute_csrrsc(hart, inst, imm_u, imm_u != 0, /*is_set=*/false);

        // Memory ordering: architectural no-op in single-Hart non-cached interpreter
        case Opcode::Fence:
        case Opcode::FenceI:
            hart.set_pc(next_pc);
            return std::nullopt;

        // Environment call / Breakpoint traps (PC intentionally left at faulting instruction)
        case Opcode::Ecall:
            return TrapInfo{static_cast<ExceptionCode>(8 + static_cast<unsigned>(hart.csrs().mode)), 0};
        case Opcode::Mret: case Opcode::Sret:
            if (hart.return_from_trap(inst.opcode == Opcode::Mret)) return std::nullopt;
            return TrapInfo{ExceptionCode::IllegalInstruction, inst.raw};
        case Opcode::SfenceVma:
            if (hart.csrs().mode == Mode::User || (hart.csrs().mode == Mode::Supervisor &&
                (hart.csrs().reg[0x300] & status::tvm))) {
                return TrapInfo{ExceptionCode::IllegalInstruction, inst.raw};
            }
            // No TLB: every reference already walks the current page tables.
            hart.set_pc(next_pc);
            return std::nullopt;
        case Opcode::Wfi:
            if (hart.csrs().mode == Mode::User || (hart.csrs().mode != Mode::Machine &&
                (hart.csrs().reg[0x300] & status::tw))) {
                return TrapInfo{ExceptionCode::IllegalInstruction, inst.raw};
            }
            hart.waiting = true;
            hart.set_pc(next_pc);
            return std::nullopt;

        case Opcode::Ebreak:
            return TrapInfo{ExceptionCode::Breakpoint, pc};

        // Unimplemented extensions (M, A, Zicsr, Privileged) explicitly trap rather than silently skip
        default:
            return TrapInfo{ExceptionCode::IllegalInstruction, inst.raw};
    }
}

} // namespace wuwacp

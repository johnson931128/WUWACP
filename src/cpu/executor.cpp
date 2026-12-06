#include "wuwacp/cpu/executor.hpp"

#include "wuwacp/cpu/hart.hpp"

#include <cstdint>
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

        // Memory ordering: architectural no-op in single-Hart non-cached interpreter
        case Opcode::Fence:
        case Opcode::FenceI:
            hart.set_pc(next_pc);
            return std::nullopt;

        // Environment call / Breakpoint traps (PC intentionally left at faulting instruction)
        case Opcode::Ecall:
            return TrapInfo{ExceptionCode::EnvironmentCallFromMMode, 0};

        case Opcode::Ebreak:
            return TrapInfo{ExceptionCode::Breakpoint, pc};

        // Unimplemented extensions (M, A, Zicsr, Privileged) explicitly trap rather than silently skip
        default:
            return TrapInfo{ExceptionCode::IllegalInstruction, inst.raw};
    }
}

} // namespace wuwacp

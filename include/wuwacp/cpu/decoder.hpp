#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace wuwacp {

// Canonical decoded opcodes for the initial target ISA:
// rv64imac_zicsr_zifencei plus privileged system instructions.
// 16-bit RVC instructions expand into their canonical 32-bit equivalents
// with DecodedInstruction::length == 2.
enum class Opcode : std::uint8_t {
    // RV64I — Upper immediate and unconditional jumps
    Lui,
    Auipc,
    Jal,
    Jalr,

    // RV64I — Conditional branches
    Beq,
    Bne,
    Blt,
    Bge,
    Bltu,
    Bgeu,

    // RV64I — Loads
    Lb,
    Lh,
    Lw,
    Ld,
    Lbu,
    Lhu,
    Lwu,

    // RV64I — Stores
    Sb,
    Sh,
    Sw,
    Sd,

    // RV64I — Register-immediate arithmetic and shifts (64-bit)
    Addi,
    Slti,
    Sltiu,
    Xori,
    Ori,
    Andi,
    Slli,
    Srli,
    Srai,

    // RV64I — Register-register arithmetic and shifts (64-bit)
    Add,
    Sub,
    Sll,
    Slt,
    Sltu,
    Xor,
    Srl,
    Sra,
    Or,
    And,

    // RV64I — Word arithmetic and shifts (32-bit result sign-extended to 64-bit)
    Addiw,
    Slliw,
    Srliw,
    Sraiw,
    Addw,
    Subw,
    Sllw,
    Srlw,
    Sraw,

    // RV64I / Zifencei — Memory ordering
    Fence,
    FenceI,

    // Privileged / System
    Ecall,
    Ebreak,
    Mret,
    Sret,
    Wfi,
    SfenceVma,

    // Zicsr — Control and status register instructions
    Csrrw,
    Csrrs,
    Csrrc,
    Csrrwi,
    Csrrsi,
    Csrrci,

    // M extension — 64-bit multiply / divide
    Mul,
    Mulh,
    Mulhsu,
    Mulhu,
    Div,
    Divu,
    Rem,
    Remu,

    // M extension — 32-bit word multiply / divide
    Mulw,
    Divw,
    Divuw,
    Remw,
    Remuw,

    // A extension — 32-bit word atomics
    LrW,
    ScW,
    AmoSwapW,
    AmoAddW,
    AmoXorW,
    AmoAndW,
    AmoOrW,
    AmoMinW,
    AmoMaxW,
    AmoMinuW,
    AmoMaxuW,

    // A extension — 64-bit doubleword atomics
    LrD,
    ScD,
    AmoSwapD,
    AmoAddD,
    AmoXorD,
    AmoAndD,
    AmoOrD,
    AmoMinD,
    AmoMaxD,
    AmoMinuD,
    AmoMaxuD,
};

struct DecodedInstruction {
    Opcode opcode = Opcode::Addi;
    std::uint8_t rd = 0;
    std::uint8_t rs1 = 0;
    std::uint8_t rs2 = 0;
    // Sign-extended immediate for I/S/B/U/J/RVC, shift amount for shifts,
    // or zero-extended 5-bit uimm for CSRRWI/CSRRSI/CSRRCI.
    std::int64_t imm = 0;
    std::uint16_t csr = 0;
    bool acquire = false;
    bool release = false;
    std::uint8_t fence_pred = 0;
    std::uint8_t fence_succ = 0;
    std::uint8_t length = 4;
    std::uint32_t raw = 0;
};

// Returns true when the first 16-bit parcel encodes a compressed (RVC) instruction.
[[nodiscard]] constexpr bool is_compressed_instruction(
    std::uint16_t first_halfword
) noexcept {
    return (first_halfword & 0b11u) != 0b11u;
}

// Decodes a 16-bit RV64C instruction. Returns std::nullopt on illegal or unsupported encodings.
[[nodiscard]] std::optional<DecodedInstruction> decode_16(
    std::uint16_t raw
) noexcept;

// Decodes a 32-bit RV64IMA_Zicsr_Zifencei/System instruction.
// Returns std::nullopt on illegal, compressed, >32-bit, or unsupported encodings.
[[nodiscard]] std::optional<DecodedInstruction> decode_32(
    std::uint32_t raw
) noexcept;

// Dispatches to decode_16 (low 16 bits) or decode_32 based on raw[1:0].
[[nodiscard]] std::optional<DecodedInstruction> decode(
    std::uint32_t raw
) noexcept;

[[nodiscard]] std::string_view opcode_name(Opcode opcode) noexcept;

} // namespace wuwacp

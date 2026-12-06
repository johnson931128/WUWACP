#include "wuwacp/cpu/decoder.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace wuwacp {

namespace {

// 32-bit major opcodes (inst[6:0]), RISC-V Unprivileged Spec Table 24.1.
constexpr std::uint32_t kOpcodeLoad     = 0b0000011u;
constexpr std::uint32_t kOpcodeMiscMem  = 0b0001111u;
constexpr std::uint32_t kOpcodeOpImm    = 0b0010011u;
constexpr std::uint32_t kOpcodeAuipc    = 0b0010111u;
constexpr std::uint32_t kOpcodeOpImm32  = 0b0011011u;
constexpr std::uint32_t kOpcodeStore    = 0b0100011u;
constexpr std::uint32_t kOpcodeAmo      = 0b0101111u;
constexpr std::uint32_t kOpcodeOp       = 0b0110011u;
constexpr std::uint32_t kOpcodeLui      = 0b0110111u;
constexpr std::uint32_t kOpcodeOp32     = 0b0111011u;
constexpr std::uint32_t kOpcodeBranch   = 0b1100011u;
constexpr std::uint32_t kOpcodeJalr     = 0b1100111u;
constexpr std::uint32_t kOpcodeJal      = 0b1101111u;
constexpr std::uint32_t kOpcodeSystem   = 0b1110011u;

// Instruction length encoding masks, RISC-V Unprivileged Spec Section 1.2.
constexpr std::uint32_t kBaseLengthMask      = 0b11u;
constexpr std::uint32_t kBaseLength32Value   = 0b11u;
constexpr std::uint32_t kExtendedLengthMask  = 0b11111u;
constexpr std::uint32_t kExtendedLengthValue = 0b11111u;

// Privileged SYSTEM exact encodings (funct3 == 000).
constexpr std::uint32_t kInstEcall  = 0x00000073u;
constexpr std::uint32_t kInstEbreak = 0x00100073u;
constexpr std::uint32_t kInstSret   = 0x10200073u;
constexpr std::uint32_t kInstWfi    = 0x10500073u;
constexpr std::uint32_t kInstMret   = 0x30200073u;

// funct7 constants.
constexpr std::uint32_t kFunct7Zero      = 0b0000000u;
constexpr std::uint32_t kFunct7MExt      = 0b0000001u;
constexpr std::uint32_t kFunct7SfenceVma = 0b0001001u;
constexpr std::uint32_t kFunct7Alt       = 0b0100000u;

// funct6 constants for RV64I 6-bit immediate shifts.
constexpr std::uint32_t kFunct6Zero = 0b000000u;
constexpr std::uint32_t kFunct6Alt  = 0b010000u;

// AMO funct5 constants (inst[31:27]), RISC-V Unprivileged Spec Chapter 8.
constexpr std::uint32_t kAmoAdd   = 0b00000u;
constexpr std::uint32_t kAmoSwap  = 0b00001u;
constexpr std::uint32_t kAmoLr    = 0b00010u;
constexpr std::uint32_t kAmoSc    = 0b00011u;
constexpr std::uint32_t kAmoXor   = 0b00100u;
constexpr std::uint32_t kAmoOr    = 0b01000u;
constexpr std::uint32_t kAmoAnd   = 0b01100u;
constexpr std::uint32_t kAmoMin   = 0b10000u;
constexpr std::uint32_t kAmoMax   = 0b10100u;
constexpr std::uint32_t kAmoMinu  = 0b11000u;
constexpr std::uint32_t kAmoMaxu  = 0b11100u;

// Standard register indices referenced implicitly by RVC expansions.
constexpr std::uint8_t kRegZero = 0;
constexpr std::uint8_t kRegRa   = 1;
constexpr std::uint8_t kRegSp   = 2;
constexpr std::uint8_t kCompressedRegBase = 8;

[[nodiscard]] constexpr std::uint32_t bits(
    std::uint32_t value,
    unsigned hi,
    unsigned lo
) noexcept {
    const unsigned width = hi - lo + 1u;
    const std::uint32_t mask =
        (width == 32u) ? 0xFFFFFFFFu : ((std::uint32_t{1} << width) - 1u);
    return (value >> lo) & mask;
}

template <unsigned BitWidth>
[[nodiscard]] constexpr std::int64_t sign_extend(std::uint64_t value) noexcept {
    static_assert(BitWidth >= 1 && BitWidth <= 64);
    if constexpr (BitWidth == 64) {
        return static_cast<std::int64_t>(value);
    } else {
        const std::uint64_t mask = (std::uint64_t{1} << BitWidth) - 1u;
        const std::uint64_t sign_bit = std::uint64_t{1} << (BitWidth - 1u);
        const std::uint64_t masked = value & mask;
        return static_cast<std::int64_t>((masked ^ sign_bit) - sign_bit);
    }
}

[[nodiscard]] constexpr std::int64_t decode_i_imm(std::uint32_t raw) noexcept {
    return sign_extend<12>(bits(raw, 31, 20));
}

[[nodiscard]] constexpr std::int64_t decode_s_imm(std::uint32_t raw) noexcept {
    const std::uint64_t imm = (std::uint64_t{bits(raw, 31, 25)} << 5) |
                              std::uint64_t{bits(raw, 11, 7)};
    return sign_extend<12>(imm);
}

[[nodiscard]] constexpr std::int64_t decode_b_imm(std::uint32_t raw) noexcept {
    const std::uint64_t imm = (std::uint64_t{bits(raw, 31, 31)} << 12) |
                              (std::uint64_t{bits(raw, 7, 7)} << 11) |
                              (std::uint64_t{bits(raw, 30, 25)} << 5) |
                              (std::uint64_t{bits(raw, 11, 8)} << 1);
    return sign_extend<13>(imm);
}

[[nodiscard]] constexpr std::int64_t decode_u_imm(std::uint32_t raw) noexcept {
    return sign_extend<32>(raw & 0xFFFFF000u);
}

[[nodiscard]] constexpr std::int64_t decode_j_imm(std::uint32_t raw) noexcept {
    const std::uint64_t imm = (std::uint64_t{bits(raw, 31, 31)} << 20) |
                              (std::uint64_t{bits(raw, 19, 12)} << 12) |
                              (std::uint64_t{bits(raw, 20, 20)} << 11) |
                              (std::uint64_t{bits(raw, 30, 21)} << 1);
    return sign_extend<21>(imm);
}

[[nodiscard]] DecodedInstruction make_inst_32(
    Opcode opcode,
    std::uint32_t raw
) noexcept {
    DecodedInstruction inst{};
    inst.opcode = opcode;
    inst.length = 4;
    inst.raw = raw;
    return inst;
}

[[nodiscard]] DecodedInstruction make_inst_16(
    Opcode opcode,
    std::uint16_t raw
) noexcept {
    DecodedInstruction inst{};
    inst.opcode = opcode;
    inst.length = 2;
    inst.raw = raw;
    return inst;
}

[[nodiscard]] std::optional<DecodedInstruction> decode_load(
    std::uint32_t raw
) noexcept {
    Opcode opcode{};
    switch (bits(raw, 14, 12)) {
        case 0b000u: opcode = Opcode::Lb; break;
        case 0b001u: opcode = Opcode::Lh; break;
        case 0b010u: opcode = Opcode::Lw; break;
        case 0b011u: opcode = Opcode::Ld; break;
        case 0b100u: opcode = Opcode::Lbu; break;
        case 0b101u: opcode = Opcode::Lhu; break;
        case 0b110u: opcode = Opcode::Lwu; break;
        default: return std::nullopt;
    }

    DecodedInstruction inst = make_inst_32(opcode, raw);
    inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
    inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
    inst.imm = decode_i_imm(raw);
    return inst;
}

[[nodiscard]] std::optional<DecodedInstruction> decode_store(
    std::uint32_t raw
) noexcept {
    Opcode opcode{};
    switch (bits(raw, 14, 12)) {
        case 0b000u: opcode = Opcode::Sb; break;
        case 0b001u: opcode = Opcode::Sh; break;
        case 0b010u: opcode = Opcode::Sw; break;
        case 0b011u: opcode = Opcode::Sd; break;
        default: return std::nullopt;
    }

    DecodedInstruction inst = make_inst_32(opcode, raw);
    inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
    inst.rs2 = static_cast<std::uint8_t>(bits(raw, 24, 20));
    inst.imm = decode_s_imm(raw);
    return inst;
}

[[nodiscard]] std::optional<DecodedInstruction> decode_branch(
    std::uint32_t raw
) noexcept {
    Opcode opcode{};
    switch (bits(raw, 14, 12)) {
        case 0b000u: opcode = Opcode::Beq; break;
        case 0b001u: opcode = Opcode::Bne; break;
        case 0b100u: opcode = Opcode::Blt; break;
        case 0b101u: opcode = Opcode::Bge; break;
        case 0b110u: opcode = Opcode::Bltu; break;
        case 0b111u: opcode = Opcode::Bgeu; break;
        default: return std::nullopt;
    }

    DecodedInstruction inst = make_inst_32(opcode, raw);
    inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
    inst.rs2 = static_cast<std::uint8_t>(bits(raw, 24, 20));
    inst.imm = decode_b_imm(raw);
    return inst;
}

[[nodiscard]] std::optional<DecodedInstruction> decode_op_imm(
    std::uint32_t raw
) noexcept {
    const std::uint32_t funct3 = bits(raw, 14, 12);
    const std::uint32_t funct6 = bits(raw, 31, 26);

    Opcode opcode{};
    std::int64_t imm = 0;

    switch (funct3) {
        case 0b000u: opcode = Opcode::Addi;  imm = decode_i_imm(raw); break;
        case 0b010u: opcode = Opcode::Slti;  imm = decode_i_imm(raw); break;
        case 0b011u: opcode = Opcode::Sltiu; imm = decode_i_imm(raw); break;
        case 0b100u: opcode = Opcode::Xori;  imm = decode_i_imm(raw); break;
        case 0b110u: opcode = Opcode::Ori;   imm = decode_i_imm(raw); break;
        case 0b111u: opcode = Opcode::Andi;  imm = decode_i_imm(raw); break;
        case 0b001u:
            if (funct6 != kFunct6Zero) {
                return std::nullopt;
            }
            opcode = Opcode::Slli;
            imm = static_cast<std::int64_t>(bits(raw, 25, 20));
            break;
        case 0b101u:
            if (funct6 == kFunct6Zero) {
                opcode = Opcode::Srli;
            } else if (funct6 == kFunct6Alt) {
                opcode = Opcode::Srai;
            } else {
                return std::nullopt;
            }
            imm = static_cast<std::int64_t>(bits(raw, 25, 20));
            break;
        default:
            return std::nullopt;
    }

    DecodedInstruction inst = make_inst_32(opcode, raw);
    inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
    inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
    inst.imm = imm;
    return inst;
}

[[nodiscard]] std::optional<DecodedInstruction> decode_op_imm_32(
    std::uint32_t raw
) noexcept {
    const std::uint32_t funct3 = bits(raw, 14, 12);
    const std::uint32_t funct7 = bits(raw, 31, 25);

    Opcode opcode{};
    std::int64_t imm = 0;

    switch (funct3) {
        case 0b000u:
            opcode = Opcode::Addiw;
            imm = decode_i_imm(raw);
            break;
        case 0b001u:
            if (funct7 != kFunct7Zero) {
                return std::nullopt;
            }
            opcode = Opcode::Slliw;
            imm = static_cast<std::int64_t>(bits(raw, 24, 20));
            break;
        case 0b101u:
            if (funct7 == kFunct7Zero) {
                opcode = Opcode::Srliw;
            } else if (funct7 == kFunct7Alt) {
                opcode = Opcode::Sraiw;
            } else {
                return std::nullopt;
            }
            imm = static_cast<std::int64_t>(bits(raw, 24, 20));
            break;
        default:
            return std::nullopt;
    }

    DecodedInstruction inst = make_inst_32(opcode, raw);
    inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
    inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
    inst.imm = imm;
    return inst;
}

[[nodiscard]] std::optional<DecodedInstruction> decode_op(
    std::uint32_t raw
) noexcept {
    const std::uint32_t funct3 = bits(raw, 14, 12);
    const std::uint32_t funct7 = bits(raw, 31, 25);

    Opcode opcode{};
    if (funct7 == kFunct7Zero) {
        switch (funct3) {
            case 0b000u: opcode = Opcode::Add; break;
            case 0b001u: opcode = Opcode::Sll; break;
            case 0b010u: opcode = Opcode::Slt; break;
            case 0b011u: opcode = Opcode::Sltu; break;
            case 0b100u: opcode = Opcode::Xor; break;
            case 0b101u: opcode = Opcode::Srl; break;
            case 0b110u: opcode = Opcode::Or; break;
            case 0b111u: opcode = Opcode::And; break;
            default: return std::nullopt;
        }
    } else if (funct7 == kFunct7Alt) {
        switch (funct3) {
            case 0b000u: opcode = Opcode::Sub; break;
            case 0b101u: opcode = Opcode::Sra; break;
            default: return std::nullopt;
        }
    } else if (funct7 == kFunct7MExt) {
        switch (funct3) {
            case 0b000u: opcode = Opcode::Mul; break;
            case 0b001u: opcode = Opcode::Mulh; break;
            case 0b010u: opcode = Opcode::Mulhsu; break;
            case 0b011u: opcode = Opcode::Mulhu; break;
            case 0b100u: opcode = Opcode::Div; break;
            case 0b101u: opcode = Opcode::Divu; break;
            case 0b110u: opcode = Opcode::Rem; break;
            case 0b111u: opcode = Opcode::Remu; break;
            default: return std::nullopt;
        }
    } else {
        return std::nullopt;
    }

    DecodedInstruction inst = make_inst_32(opcode, raw);
    inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
    inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
    inst.rs2 = static_cast<std::uint8_t>(bits(raw, 24, 20));
    return inst;
}

[[nodiscard]] std::optional<DecodedInstruction> decode_op_32(
    std::uint32_t raw
) noexcept {
    const std::uint32_t funct3 = bits(raw, 14, 12);
    const std::uint32_t funct7 = bits(raw, 31, 25);

    Opcode opcode{};
    if (funct7 == kFunct7Zero) {
        switch (funct3) {
            case 0b000u: opcode = Opcode::Addw; break;
            case 0b001u: opcode = Opcode::Sllw; break;
            case 0b101u: opcode = Opcode::Srlw; break;
            default: return std::nullopt;
        }
    } else if (funct7 == kFunct7Alt) {
        switch (funct3) {
            case 0b000u: opcode = Opcode::Subw; break;
            case 0b101u: opcode = Opcode::Sraw; break;
            default: return std::nullopt;
        }
    } else if (funct7 == kFunct7MExt) {
        switch (funct3) {
            case 0b000u: opcode = Opcode::Mulw; break;
            case 0b100u: opcode = Opcode::Divw; break;
            case 0b101u: opcode = Opcode::Divuw; break;
            case 0b110u: opcode = Opcode::Remw; break;
            case 0b111u: opcode = Opcode::Remuw; break;
            default: return std::nullopt;
        }
    } else {
        return std::nullopt;
    }

    DecodedInstruction inst = make_inst_32(opcode, raw);
    inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
    inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
    inst.rs2 = static_cast<std::uint8_t>(bits(raw, 24, 20));
    return inst;
}

[[nodiscard]] std::optional<DecodedInstruction> decode_misc_mem(
    std::uint32_t raw
) noexcept {
    const std::uint32_t funct3 = bits(raw, 14, 12);
    if (funct3 == 0b000u) {
        // Per RV64I spec, reserved fm/rs1/rd fields in FENCE are ignored
        // by base implementations for forward compatibility.
        DecodedInstruction inst = make_inst_32(Opcode::Fence, raw);
        inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
        inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
        inst.fence_pred = static_cast<std::uint8_t>(bits(raw, 27, 24));
        inst.fence_succ = static_cast<std::uint8_t>(bits(raw, 23, 20));
        return inst;
    }
    if (funct3 == 0b001u) {
        DecodedInstruction inst = make_inst_32(Opcode::FenceI, raw);
        inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
        inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
        return inst;
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<DecodedInstruction> decode_amo(
    std::uint32_t raw
) noexcept {
    const std::uint32_t funct3 = bits(raw, 14, 12);
    const std::uint32_t funct5 = bits(raw, 31, 27);
    const std::uint8_t rs2 = static_cast<std::uint8_t>(bits(raw, 24, 20));

    const bool is_word = (funct3 == 0b010u);
    const bool is_double = (funct3 == 0b011u);
    if (!is_word && !is_double) {
        return std::nullopt;
    }

    if (funct5 == kAmoLr && rs2 != 0) {
        return std::nullopt;
    }

    Opcode opcode{};
    switch (funct5) {
        case kAmoLr:   opcode = is_word ? Opcode::LrW : Opcode::LrD; break;
        case kAmoSc:   opcode = is_word ? Opcode::ScW : Opcode::ScD; break;
        case kAmoSwap: opcode = is_word ? Opcode::AmoSwapW : Opcode::AmoSwapD; break;
        case kAmoAdd:  opcode = is_word ? Opcode::AmoAddW : Opcode::AmoAddD; break;
        case kAmoXor:  opcode = is_word ? Opcode::AmoXorW : Opcode::AmoXorD; break;
        case kAmoAnd:  opcode = is_word ? Opcode::AmoAndW : Opcode::AmoAndD; break;
        case kAmoOr:   opcode = is_word ? Opcode::AmoOrW : Opcode::AmoOrD; break;
        case kAmoMin:  opcode = is_word ? Opcode::AmoMinW : Opcode::AmoMinD; break;
        case kAmoMax:  opcode = is_word ? Opcode::AmoMaxW : Opcode::AmoMaxD; break;
        case kAmoMinu: opcode = is_word ? Opcode::AmoMinuW : Opcode::AmoMinuD; break;
        case kAmoMaxu: opcode = is_word ? Opcode::AmoMaxuW : Opcode::AmoMaxuD; break;
        default: return std::nullopt;
    }

    DecodedInstruction inst = make_inst_32(opcode, raw);
    inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
    inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
    inst.rs2 = rs2;
    inst.acquire = (bits(raw, 26, 26) != 0);
    inst.release = (bits(raw, 25, 25) != 0);
    return inst;
}

[[nodiscard]] std::optional<DecodedInstruction> decode_system(
    std::uint32_t raw
) noexcept {
    const std::uint32_t funct3 = bits(raw, 14, 12);

    if (funct3 == 0b000u) {
        switch (raw) {
            case kInstEcall:  return make_inst_32(Opcode::Ecall, raw);
            case kInstEbreak: return make_inst_32(Opcode::Ebreak, raw);
            case kInstSret:   return make_inst_32(Opcode::Sret, raw);
            case kInstWfi:    return make_inst_32(Opcode::Wfi, raw);
            case kInstMret:   return make_inst_32(Opcode::Mret, raw);
            default: break;
        }

        if (bits(raw, 31, 25) == kFunct7SfenceVma && bits(raw, 11, 7) == 0) {
            DecodedInstruction inst = make_inst_32(Opcode::SfenceVma, raw);
            inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
            inst.rs2 = static_cast<std::uint8_t>(bits(raw, 24, 20));
            return inst;
        }
        return std::nullopt;
    }

    Opcode opcode{};
    bool is_immediate = false;
    switch (funct3) {
        case 0b001u: opcode = Opcode::Csrrw;  break;
        case 0b010u: opcode = Opcode::Csrrs;  break;
        case 0b011u: opcode = Opcode::Csrrc;  break;
        case 0b101u: opcode = Opcode::Csrrwi; is_immediate = true; break;
        case 0b110u: opcode = Opcode::Csrrsi; is_immediate = true; break;
        case 0b111u: opcode = Opcode::Csrrci; is_immediate = true; break;
        default: return std::nullopt;
    }

    DecodedInstruction inst = make_inst_32(opcode, raw);
    inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
    inst.csr = static_cast<std::uint16_t>(bits(raw, 31, 20));
    if (is_immediate) {
        inst.imm = static_cast<std::int64_t>(bits(raw, 19, 15));
    } else {
        inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
    }
    return inst;
}

[[nodiscard]] std::optional<DecodedInstruction> decode_rvc_q0(
    std::uint16_t raw
) noexcept {
    const std::uint32_t funct3 = bits(raw, 15, 13);
    const std::uint8_t rd_prime =
        static_cast<std::uint8_t>(kCompressedRegBase + bits(raw, 4, 2));
    const std::uint8_t rs1_prime =
        static_cast<std::uint8_t>(kCompressedRegBase + bits(raw, 9, 7));

    switch (funct3) {
        case 0b000u: {
            // C.ADDI4SPN: nzuimm[5:4|9:6|2|3] in inst[12:5]
            const std::uint64_t nzuimm =
                (std::uint64_t{bits(raw, 10, 7)} << 6) |
                (std::uint64_t{bits(raw, 12, 11)} << 4) |
                (std::uint64_t{bits(raw, 5, 5)} << 3) |
                (std::uint64_t{bits(raw, 6, 6)} << 2);
            if (nzuimm == 0) {
                return std::nullopt;
            }
            DecodedInstruction inst = make_inst_16(Opcode::Addi, raw);
            inst.rd = rd_prime;
            inst.rs1 = kRegSp;
            inst.imm = static_cast<std::int64_t>(nzuimm);
            return inst;
        }
        case 0b010u: {
            // C.LW: uimm[5:3] = inst[12:10], uimm[2] = inst[6], uimm[6] = inst[5]
            const std::uint64_t uimm =
                (std::uint64_t{bits(raw, 5, 5)} << 6) |
                (std::uint64_t{bits(raw, 12, 10)} << 3) |
                (std::uint64_t{bits(raw, 6, 6)} << 2);
            DecodedInstruction inst = make_inst_16(Opcode::Lw, raw);
            inst.rd = rd_prime;
            inst.rs1 = rs1_prime;
            inst.imm = static_cast<std::int64_t>(uimm);
            return inst;
        }
        case 0b011u: {
            // C.LD (RV64C): uimm[5:3] = inst[12:10], uimm[7:6] = inst[6:5]
            const std::uint64_t uimm =
                (std::uint64_t{bits(raw, 6, 5)} << 6) |
                (std::uint64_t{bits(raw, 12, 10)} << 3);
            DecodedInstruction inst = make_inst_16(Opcode::Ld, raw);
            inst.rd = rd_prime;
            inst.rs1 = rs1_prime;
            inst.imm = static_cast<std::int64_t>(uimm);
            return inst;
        }
        case 0b110u: {
            // C.SW: same offset layout as C.LW
            const std::uint64_t uimm =
                (std::uint64_t{bits(raw, 5, 5)} << 6) |
                (std::uint64_t{bits(raw, 12, 10)} << 3) |
                (std::uint64_t{bits(raw, 6, 6)} << 2);
            DecodedInstruction inst = make_inst_16(Opcode::Sw, raw);
            inst.rs1 = rs1_prime;
            inst.rs2 = rd_prime;
            inst.imm = static_cast<std::int64_t>(uimm);
            return inst;
        }
        case 0b111u: {
            // C.SD (RV64C): same offset layout as C.LD
            const std::uint64_t uimm =
                (std::uint64_t{bits(raw, 6, 5)} << 6) |
                (std::uint64_t{bits(raw, 12, 10)} << 3);
            DecodedInstruction inst = make_inst_16(Opcode::Sd, raw);
            inst.rs1 = rs1_prime;
            inst.rs2 = rd_prime;
            inst.imm = static_cast<std::int64_t>(uimm);
            return inst;
        }
        default:
            return std::nullopt;
    }
}

[[nodiscard]] std::optional<DecodedInstruction> decode_rvc_q1(
    std::uint16_t raw
) noexcept {
    const std::uint32_t funct3 = bits(raw, 15, 13);
    const std::uint8_t rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
    const std::uint64_t ci_imm_raw =
        (std::uint64_t{bits(raw, 12, 12)} << 5) |
        std::uint64_t{bits(raw, 6, 2)};

    switch (funct3) {
        case 0b000u: {
            // C.NOP (rd=0, imm=0), C.ADDI, and HINT encodings (rd=0 or imm=0).
            DecodedInstruction inst = make_inst_16(Opcode::Addi, raw);
            inst.rd = rd;
            inst.rs1 = rd;
            inst.imm = sign_extend<6>(ci_imm_raw);
            return inst;
        }
        case 0b001u: {
            // C.ADDIW (RV64C): rd == 0 is reserved.
            if (rd == kRegZero) {
                return std::nullopt;
            }
            DecodedInstruction inst = make_inst_16(Opcode::Addiw, raw);
            inst.rd = rd;
            inst.rs1 = rd;
            inst.imm = sign_extend<6>(ci_imm_raw);
            return inst;
        }
        case 0b010u: {
            // C.LI: rd == 0 is a HINT (ADDI x0, x0, imm).
            DecodedInstruction inst = make_inst_16(Opcode::Addi, raw);
            inst.rd = rd;
            inst.rs1 = kRegZero;
            inst.imm = sign_extend<6>(ci_imm_raw);
            return inst;
        }
        case 0b011u: {
            if (rd == kRegSp) {
                // C.ADDI16SP: nzimm[9|4|6|8:7|5] in inst[12], inst[6:2]
                const std::uint64_t nzimm_raw =
                    (std::uint64_t{bits(raw, 12, 12)} << 9) |
                    (std::uint64_t{bits(raw, 4, 3)} << 7) |
                    (std::uint64_t{bits(raw, 5, 5)} << 6) |
                    (std::uint64_t{bits(raw, 2, 2)} << 5) |
                    (std::uint64_t{bits(raw, 6, 6)} << 4);
                if (nzimm_raw == 0) {
                    return std::nullopt;
                }
                DecodedInstruction inst = make_inst_16(Opcode::Addi, raw);
                inst.rd = kRegSp;
                inst.rs1 = kRegSp;
                inst.imm = sign_extend<10>(nzimm_raw);
                return inst;
            }

            // C.LUI: nzimm == 0 is reserved; rd == 0 with nzimm != 0 is a HINT.
            if (ci_imm_raw == 0) {
                return std::nullopt;
            }
            DecodedInstruction inst = make_inst_16(Opcode::Lui, raw);
            inst.rd = rd;
            inst.imm = sign_extend<18>(ci_imm_raw << 12);
            return inst;
        }
        case 0b100u: {
            const std::uint32_t sub_op = bits(raw, 11, 10);
            const std::uint8_t rd_prime =
                static_cast<std::uint8_t>(kCompressedRegBase + bits(raw, 9, 7));

            if (sub_op == 0b00u) {
                // C.SRLI (RV64C): 6-bit shamt; shamt == 0 is a HINT.
                DecodedInstruction inst = make_inst_16(Opcode::Srli, raw);
                inst.rd = rd_prime;
                inst.rs1 = rd_prime;
                inst.imm = static_cast<std::int64_t>(ci_imm_raw);
                return inst;
            }
            if (sub_op == 0b01u) {
                // C.SRAI (RV64C): 6-bit shamt; shamt == 0 is a HINT.
                DecodedInstruction inst = make_inst_16(Opcode::Srai, raw);
                inst.rd = rd_prime;
                inst.rs1 = rd_prime;
                inst.imm = static_cast<std::int64_t>(ci_imm_raw);
                return inst;
            }
            if (sub_op == 0b10u) {
                // C.ANDI
                DecodedInstruction inst = make_inst_16(Opcode::Andi, raw);
                inst.rd = rd_prime;
                inst.rs1 = rd_prime;
                inst.imm = sign_extend<6>(ci_imm_raw);
                return inst;
            }

            // sub_op == 0b11: CA-format register-register operations.
            const std::uint32_t bit12 = bits(raw, 12, 12);
            const std::uint32_t funct2 = bits(raw, 6, 5);
            const std::uint8_t rs2_prime =
                static_cast<std::uint8_t>(kCompressedRegBase + bits(raw, 4, 2));

            Opcode opcode{};
            if (bit12 == 0) {
                switch (funct2) {
                    case 0b00u: opcode = Opcode::Sub; break;
                    case 0b01u: opcode = Opcode::Xor; break;
                    case 0b10u: opcode = Opcode::Or;  break;
                    case 0b11u: opcode = Opcode::And; break;
                    default: return std::nullopt;
                }
            } else {
                switch (funct2) {
                    case 0b00u: opcode = Opcode::Subw; break;
                    case 0b01u: opcode = Opcode::Addw; break;
                    default: return std::nullopt;
                }
            }

            DecodedInstruction inst = make_inst_16(opcode, raw);
            inst.rd = rd_prime;
            inst.rs1 = rd_prime;
            inst.rs2 = rs2_prime;
            return inst;
        }
        case 0b101u: {
            // C.J: offset[11|4|9:8|10|6|7|3:1|5] in inst[12:2]
            const std::uint64_t offset_raw =
                (std::uint64_t{bits(raw, 12, 12)} << 11) |
                (std::uint64_t{bits(raw, 8, 8)} << 10) |
                (std::uint64_t{bits(raw, 10, 9)} << 8) |
                (std::uint64_t{bits(raw, 6, 6)} << 7) |
                (std::uint64_t{bits(raw, 7, 7)} << 6) |
                (std::uint64_t{bits(raw, 2, 2)} << 5) |
                (std::uint64_t{bits(raw, 11, 11)} << 4) |
                (std::uint64_t{bits(raw, 5, 3)} << 1);
            DecodedInstruction inst = make_inst_16(Opcode::Jal, raw);
            inst.rd = kRegZero;
            inst.imm = sign_extend<12>(offset_raw);
            return inst;
        }
        case 0b110u:
        case 0b111u: {
            // C.BEQZ / C.BNEZ: offset[8|4:3] = inst[12:10], offset[7:6|2:1|5] = inst[6:2]
            const std::uint64_t offset_raw =
                (std::uint64_t{bits(raw, 12, 12)} << 8) |
                (std::uint64_t{bits(raw, 6, 5)} << 6) |
                (std::uint64_t{bits(raw, 2, 2)} << 5) |
                (std::uint64_t{bits(raw, 11, 10)} << 3) |
                (std::uint64_t{bits(raw, 4, 3)} << 1);
            const Opcode opcode = (funct3 == 0b110u) ? Opcode::Beq : Opcode::Bne;
            DecodedInstruction inst = make_inst_16(opcode, raw);
            inst.rs1 = static_cast<std::uint8_t>(kCompressedRegBase + bits(raw, 9, 7));
            inst.rs2 = kRegZero;
            inst.imm = sign_extend<9>(offset_raw);
            return inst;
        }
        default:
            return std::nullopt;
    }
}

[[nodiscard]] std::optional<DecodedInstruction> decode_rvc_q2(
    std::uint16_t raw
) noexcept {
    const std::uint32_t funct3 = bits(raw, 15, 13);
    const std::uint8_t rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
    const std::uint8_t rs2 = static_cast<std::uint8_t>(bits(raw, 6, 2));

    switch (funct3) {
        case 0b000u: {
            // C.SLLI (RV64C): 6-bit shamt; rd == 0 or shamt == 0 are HINTs.
            const std::uint64_t shamt =
                (std::uint64_t{bits(raw, 12, 12)} << 5) |
                std::uint64_t{bits(raw, 6, 2)};
            DecodedInstruction inst = make_inst_16(Opcode::Slli, raw);
            inst.rd = rd;
            inst.rs1 = rd;
            inst.imm = static_cast<std::int64_t>(shamt);
            return inst;
        }
        case 0b010u: {
            // C.LWSP: rd == 0 is reserved.
            if (rd == kRegZero) {
                return std::nullopt;
            }
            const std::uint64_t uimm =
                (std::uint64_t{bits(raw, 3, 2)} << 6) |
                (std::uint64_t{bits(raw, 12, 12)} << 5) |
                (std::uint64_t{bits(raw, 6, 4)} << 2);
            DecodedInstruction inst = make_inst_16(Opcode::Lw, raw);
            inst.rd = rd;
            inst.rs1 = kRegSp;
            inst.imm = static_cast<std::int64_t>(uimm);
            return inst;
        }
        case 0b011u: {
            // C.LDSP (RV64C): rd == 0 is reserved.
            if (rd == kRegZero) {
                return std::nullopt;
            }
            const std::uint64_t uimm =
                (std::uint64_t{bits(raw, 4, 2)} << 6) |
                (std::uint64_t{bits(raw, 12, 12)} << 5) |
                (std::uint64_t{bits(raw, 6, 5)} << 3);
            DecodedInstruction inst = make_inst_16(Opcode::Ld, raw);
            inst.rd = rd;
            inst.rs1 = kRegSp;
            inst.imm = static_cast<std::int64_t>(uimm);
            return inst;
        }
        case 0b100u: {
            const std::uint32_t bit12 = bits(raw, 12, 12);
            if (bit12 == 0) {
                if (rs2 == kRegZero) {
                    // C.JR: rs1 == 0 is reserved.
                    if (rd == kRegZero) {
                        return std::nullopt;
                    }
                    DecodedInstruction inst = make_inst_16(Opcode::Jalr, raw);
                    inst.rd = kRegZero;
                    inst.rs1 = rd;
                    inst.imm = 0;
                    return inst;
                }
                // C.MV: rd == 0 is a HINT (ADD x0, x0, rs2).
                DecodedInstruction inst = make_inst_16(Opcode::Add, raw);
                inst.rd = rd;
                inst.rs1 = kRegZero;
                inst.rs2 = rs2;
                return inst;
            }

            if (rs2 == kRegZero) {
                if (rd == kRegZero) {
                    // C.EBREAK
                    return make_inst_16(Opcode::Ebreak, raw);
                }
                // C.JALR -> JALR x1, 0(rs1)
                DecodedInstruction inst = make_inst_16(Opcode::Jalr, raw);
                inst.rd = kRegRa;
                inst.rs1 = rd;
                inst.imm = 0;
                return inst;
            }

            // C.ADD: rd == 0 is a HINT (ADD x0, x0, rs2).
            DecodedInstruction inst = make_inst_16(Opcode::Add, raw);
            inst.rd = rd;
            inst.rs1 = rd;
            inst.rs2 = rs2;
            return inst;
        }
        case 0b110u: {
            // C.SWSP: uimm[5:2|7:6] in inst[12:7]
            const std::uint64_t uimm =
                (std::uint64_t{bits(raw, 8, 7)} << 6) |
                (std::uint64_t{bits(raw, 12, 9)} << 2);
            DecodedInstruction inst = make_inst_16(Opcode::Sw, raw);
            inst.rs1 = kRegSp;
            inst.rs2 = rs2;
            inst.imm = static_cast<std::int64_t>(uimm);
            return inst;
        }
        case 0b111u: {
            // C.SDSP (RV64C): uimm[5:3|8:6] in inst[12:7]
            const std::uint64_t uimm =
                (std::uint64_t{bits(raw, 9, 7)} << 6) |
                (std::uint64_t{bits(raw, 12, 10)} << 3);
            DecodedInstruction inst = make_inst_16(Opcode::Sd, raw);
            inst.rs1 = kRegSp;
            inst.rs2 = rs2;
            inst.imm = static_cast<std::int64_t>(uimm);
            return inst;
        }
        default:
            return std::nullopt;
    }
}

} // namespace

std::optional<DecodedInstruction> decode_16(std::uint16_t raw) noexcept {
    switch (raw & kBaseLengthMask) {
        case 0b00u: return decode_rvc_q0(raw);
        case 0b01u: return decode_rvc_q1(raw);
        case 0b10u: return decode_rvc_q2(raw);
        default:    return std::nullopt;
    }
}

std::optional<DecodedInstruction> decode_32(std::uint32_t raw) noexcept {
    if ((raw & kBaseLengthMask) != kBaseLength32Value ||
        (raw & kExtendedLengthMask) == kExtendedLengthValue) {
        return std::nullopt;
    }

    switch (bits(raw, 6, 0)) {
        case kOpcodeLui: {
            DecodedInstruction inst = make_inst_32(Opcode::Lui, raw);
            inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
            inst.imm = decode_u_imm(raw);
            return inst;
        }
        case kOpcodeAuipc: {
            DecodedInstruction inst = make_inst_32(Opcode::Auipc, raw);
            inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
            inst.imm = decode_u_imm(raw);
            return inst;
        }
        case kOpcodeJal: {
            DecodedInstruction inst = make_inst_32(Opcode::Jal, raw);
            inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
            inst.imm = decode_j_imm(raw);
            return inst;
        }
        case kOpcodeJalr: {
            if (bits(raw, 14, 12) != 0b000u) {
                return std::nullopt;
            }
            DecodedInstruction inst = make_inst_32(Opcode::Jalr, raw);
            inst.rd = static_cast<std::uint8_t>(bits(raw, 11, 7));
            inst.rs1 = static_cast<std::uint8_t>(bits(raw, 19, 15));
            inst.imm = decode_i_imm(raw);
            return inst;
        }
        case kOpcodeBranch:  return decode_branch(raw);
        case kOpcodeLoad:    return decode_load(raw);
        case kOpcodeStore:   return decode_store(raw);
        case kOpcodeOpImm:   return decode_op_imm(raw);
        case kOpcodeOpImm32: return decode_op_imm_32(raw);
        case kOpcodeOp:      return decode_op(raw);
        case kOpcodeOp32:    return decode_op_32(raw);
        case kOpcodeMiscMem: return decode_misc_mem(raw);
        case kOpcodeAmo:     return decode_amo(raw);
        case kOpcodeSystem:  return decode_system(raw);
        default:             return std::nullopt;
    }
}

std::optional<DecodedInstruction> decode(std::uint32_t raw) noexcept {
    const auto low_half = static_cast<std::uint16_t>(raw & 0xFFFFu);
    if (is_compressed_instruction(low_half)) {
        return decode_16(low_half);
    }
    return decode_32(raw);
}

std::string_view opcode_name(Opcode opcode) noexcept {
    switch (opcode) {
        case Opcode::Lui:       return "lui";
        case Opcode::Auipc:     return "auipc";
        case Opcode::Jal:       return "jal";
        case Opcode::Jalr:      return "jalr";
        case Opcode::Beq:       return "beq";
        case Opcode::Bne:       return "bne";
        case Opcode::Blt:       return "blt";
        case Opcode::Bge:       return "bge";
        case Opcode::Bltu:      return "bltu";
        case Opcode::Bgeu:      return "bgeu";
        case Opcode::Lb:        return "lb";
        case Opcode::Lh:        return "lh";
        case Opcode::Lw:        return "lw";
        case Opcode::Ld:        return "ld";
        case Opcode::Lbu:       return "lbu";
        case Opcode::Lhu:       return "lhu";
        case Opcode::Lwu:       return "lwu";
        case Opcode::Sb:        return "sb";
        case Opcode::Sh:        return "sh";
        case Opcode::Sw:        return "sw";
        case Opcode::Sd:        return "sd";
        case Opcode::Addi:      return "addi";
        case Opcode::Slti:      return "slti";
        case Opcode::Sltiu:     return "sltiu";
        case Opcode::Xori:      return "xori";
        case Opcode::Ori:       return "ori";
        case Opcode::Andi:      return "andi";
        case Opcode::Slli:      return "slli";
        case Opcode::Srli:      return "srli";
        case Opcode::Srai:      return "srai";
        case Opcode::Add:       return "add";
        case Opcode::Sub:       return "sub";
        case Opcode::Sll:       return "sll";
        case Opcode::Slt:       return "slt";
        case Opcode::Sltu:      return "sltu";
        case Opcode::Xor:       return "xor";
        case Opcode::Srl:       return "srl";
        case Opcode::Sra:       return "sra";
        case Opcode::Or:        return "or";
        case Opcode::And:       return "and";
        case Opcode::Addiw:     return "addiw";
        case Opcode::Slliw:     return "slliw";
        case Opcode::Srliw:     return "srliw";
        case Opcode::Sraiw:     return "sraiw";
        case Opcode::Addw:      return "addw";
        case Opcode::Subw:      return "subw";
        case Opcode::Sllw:      return "sllw";
        case Opcode::Srlw:      return "srlw";
        case Opcode::Sraw:      return "sraw";
        case Opcode::Fence:     return "fence";
        case Opcode::FenceI:    return "fence.i";
        case Opcode::Ecall:     return "ecall";
        case Opcode::Ebreak:    return "ebreak";
        case Opcode::Mret:      return "mret";
        case Opcode::Sret:      return "sret";
        case Opcode::Wfi:       return "wfi";
        case Opcode::SfenceVma: return "sfence.vma";
        case Opcode::Csrrw:     return "csrrw";
        case Opcode::Csrrs:     return "csrrs";
        case Opcode::Csrrc:     return "csrrc";
        case Opcode::Csrrwi:    return "csrrwi";
        case Opcode::Csrrsi:    return "csrrsi";
        case Opcode::Csrrci:    return "csrrci";
        case Opcode::Mul:       return "mul";
        case Opcode::Mulh:      return "mulh";
        case Opcode::Mulhsu:    return "mulhsu";
        case Opcode::Mulhu:     return "mulhu";
        case Opcode::Div:       return "div";
        case Opcode::Divu:      return "divu";
        case Opcode::Rem:       return "rem";
        case Opcode::Remu:      return "remu";
        case Opcode::Mulw:      return "mulw";
        case Opcode::Divw:      return "divw";
        case Opcode::Divuw:     return "divuw";
        case Opcode::Remw:      return "remw";
        case Opcode::Remuw:     return "remuw";
        case Opcode::LrW:       return "lr.w";
        case Opcode::ScW:       return "sc.w";
        case Opcode::AmoSwapW:  return "amoswap.w";
        case Opcode::AmoAddW:   return "amoadd.w";
        case Opcode::AmoXorW:   return "amoxor.w";
        case Opcode::AmoAndW:   return "amoand.w";
        case Opcode::AmoOrW:    return "amoor.w";
        case Opcode::AmoMinW:   return "amomin.w";
        case Opcode::AmoMaxW:   return "amomax.w";
        case Opcode::AmoMinuW:  return "amominu.w";
        case Opcode::AmoMaxuW:  return "amomaxu.w";
        case Opcode::LrD:       return "lr.d";
        case Opcode::ScD:       return "sc.d";
        case Opcode::AmoSwapD:  return "amoswap.d";
        case Opcode::AmoAddD:   return "amoadd.d";
        case Opcode::AmoXorD:   return "amoxor.d";
        case Opcode::AmoAndD:   return "amoand.d";
        case Opcode::AmoOrD:    return "amoor.d";
        case Opcode::AmoMinD:   return "amomin.d";
        case Opcode::AmoMaxD:   return "amomax.d";
        case Opcode::AmoMinuD:  return "amominu.d";
        case Opcode::AmoMaxuD:  return "amomaxu.d";
    }
    return "unknown";
}

} // namespace wuwacp

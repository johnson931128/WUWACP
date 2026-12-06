#include "wuwacp/cpu/decoder.hpp"

#include <cstdint>
#include <iostream>
#include <string_view>

namespace {

int g_failures = 0;

void check(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        ++g_failures;
    }
}

using wuwacp::DecodedInstruction;
using wuwacp::Opcode;

// Independent reference encoders for building test vectors from RISC-V fields.
constexpr std::uint32_t encode_r(
    std::uint32_t funct7,
    std::uint32_t rs2,
    std::uint32_t rs1,
    std::uint32_t funct3,
    std::uint32_t rd,
    std::uint32_t opcode
) noexcept {
    return (funct7 << 25) | (rs2 << 20) | (rs1 << 15) |
           (funct3 << 12) | (rd << 7) | opcode;
}

constexpr std::uint32_t encode_i(
    std::int32_t imm12,
    std::uint32_t rs1,
    std::uint32_t funct3,
    std::uint32_t rd,
    std::uint32_t opcode
) noexcept {
    return ((static_cast<std::uint32_t>(imm12) & 0xFFFu) << 20) |
           (rs1 << 15) | (funct3 << 12) | (rd << 7) | opcode;
}

constexpr std::uint32_t encode_s(
    std::int32_t imm12,
    std::uint32_t rs2,
    std::uint32_t rs1,
    std::uint32_t funct3,
    std::uint32_t opcode
) noexcept {
    const std::uint32_t u = static_cast<std::uint32_t>(imm12) & 0xFFFu;
    return ((u >> 5) << 25) | (rs2 << 20) | (rs1 << 15) |
           (funct3 << 12) | ((u & 0x1Fu) << 7) | opcode;
}

constexpr std::uint32_t encode_b(
    std::int32_t imm13,
    std::uint32_t rs2,
    std::uint32_t rs1,
    std::uint32_t funct3,
    std::uint32_t opcode
) noexcept {
    const std::uint32_t u = static_cast<std::uint32_t>(imm13) & 0x1FFEu;
    return (((u >> 12) & 1u) << 31) |
           (((u >> 5) & 0x3Fu) << 25) |
           (rs2 << 20) |
           (rs1 << 15) |
           (funct3 << 12) |
           (((u >> 1) & 0xFu) << 8) |
           (((u >> 11) & 1u) << 7) |
           opcode;
}

constexpr std::uint32_t encode_u(
    std::uint32_t imm_hi20,
    std::uint32_t rd,
    std::uint32_t opcode
) noexcept {
    return (imm_hi20 & 0xFFFFF000u) | (rd << 7) | opcode;
}

constexpr std::uint32_t encode_j(
    std::int32_t imm21,
    std::uint32_t rd,
    std::uint32_t opcode
) noexcept {
    const std::uint32_t u = static_cast<std::uint32_t>(imm21) & 0x1FFFFEu;
    return (((u >> 20) & 1u) << 31) |
           (((u >> 1) & 0x3FFu) << 21) |
           (((u >> 11) & 1u) << 20) |
           (((u >> 12) & 0xFFu) << 12) |
           (rd << 7) |
           opcode;
}

void test_rv64i_upper_and_jumps() {
    // LUI x5, 0x80000 -> sign-extended to 0xFFFFFFFF80000000 (-2147483648)
    {
        const auto inst = wuwacp::decode_32(encode_u(0x80000000u, 5, 0x37u));
        check(inst.has_value(), "LUI decodes");
        if (inst) {
            check(inst->opcode == Opcode::Lui, "LUI opcode");
            check(inst->rd == 5, "LUI rd");
            check(inst->imm == -2147483648LL, "LUI sign-extends bit 31 to 64-bit");
            check(inst->length == 4, "LUI length");
        }
    }

    // AUIPC x10, 0x12345000
    {
        const auto inst = wuwacp::decode_32(encode_u(0x12345000u, 10, 0x17u));
        check(inst.has_value(), "AUIPC decodes");
        if (inst) {
            check(inst->opcode == Opcode::Auipc, "AUIPC opcode");
            check(inst->rd == 10, "AUIPC rd");
            check(inst->imm == 0x12345000LL, "AUIPC positive imm");
        }
    }

    // JAL x1, -4 (real RV encoding: 0xFFDFF0EF)
    {
        const auto inst = wuwacp::decode_32(0xFFDFF0EFu);
        check(inst.has_value(), "JAL -4 decodes");
        if (inst) {
            check(inst->opcode == Opcode::Jal, "JAL opcode");
            check(inst->rd == 1, "JAL rd=x1");
            check(inst->imm == -4, "JAL imm=-4");
        }
    }

    // JAL extreme offsets: +1048574 and -1048576
    {
        const auto pos = wuwacp::decode_32(encode_j(1048574, 2, 0x6Fu));
        const auto neg = wuwacp::decode_32(encode_j(-1048576, 0, 0x6Fu));
        check(pos && pos->imm == 1048574, "JAL max positive offset");
        check(neg && neg->imm == -1048576, "JAL max negative offset");
    }

    // JALR x0, 0(x1) -> RET (0x00008067)
    {
        const auto inst = wuwacp::decode_32(0x00008067u);
        check(inst.has_value(), "JALR RET decodes");
        if (inst) {
            check(inst->opcode == Opcode::Jalr, "JALR opcode");
            check(inst->rd == 0 && inst->rs1 == 1 && inst->imm == 0, "JALR fields");
        }
    }

    // JALR with non-zero funct3 must be illegal
    check(!wuwacp::decode_32(encode_i(0, 1, 0b001u, 0, 0x67u)).has_value(),
          "JALR rejects non-zero funct3");
}

void test_rv64i_branches() {
    struct BranchCase {
        std::uint32_t funct3;
        Opcode opcode;
        std::int32_t offset;
    };
    const BranchCase cases[] = {
        {0b000u, Opcode::Beq,  8},
        {0b001u, Opcode::Bne,  -16},
        {0b100u, Opcode::Blt,  4094},
        {0b101u, Opcode::Bge,  -4096},
        {0b110u, Opcode::Bltu, 2},
        {0b111u, Opcode::Bgeu, -2},
    };

    for (const auto& c : cases) {
        const auto raw = encode_b(c.offset, 12, 11, c.funct3, 0x63u);
        const auto inst = wuwacp::decode_32(raw);
        check(inst.has_value(), "Branch decodes");
        if (inst) {
            check(inst->opcode == c.opcode, "Branch opcode");
            check(inst->rs1 == 11 && inst->rs2 == 12, "Branch regs");
            check(inst->imm == c.offset, "Branch offset");
        }
    }

    check(!wuwacp::decode_32(encode_b(4, 1, 2, 0b010u, 0x63u)).has_value(),
          "Branch rejects funct3=010");
    check(!wuwacp::decode_32(encode_b(4, 1, 2, 0b011u, 0x63u)).has_value(),
          "Branch rejects funct3=011");
}

void test_rv64i_loads_and_stores() {
    const Opcode load_ops[] = {
        Opcode::Lb, Opcode::Lh, Opcode::Lw, Opcode::Ld,
        Opcode::Lbu, Opcode::Lhu, Opcode::Lwu,
    };
    for (std::uint32_t f3 = 0; f3 < 7; ++f3) {
        const auto inst = wuwacp::decode_32(encode_i(-2048, 2, f3, 7, 0x03u));
        check(inst && inst->opcode == load_ops[f3] &&
              inst->rd == 7 && inst->rs1 == 2 && inst->imm == -2048,
              "Load decode and min negative imm");
    }
    check(!wuwacp::decode_32(encode_i(0, 2, 0b111u, 7, 0x03u)).has_value(),
          "Load rejects funct3=111");

    const Opcode store_ops[] = {Opcode::Sb, Opcode::Sh, Opcode::Sw, Opcode::Sd};
    for (std::uint32_t f3 = 0; f3 < 4; ++f3) {
        const auto inst = wuwacp::decode_32(encode_s(2047, 9, 8, f3, 0x23u));
        check(inst && inst->opcode == store_ops[f3] &&
              inst->rs1 == 8 && inst->rs2 == 9 && inst->imm == 2047,
              "Store decode and max positive imm");
        const auto neg = wuwacp::decode_32(encode_s(-1, 9, 8, f3, 0x23u));
        check(neg && neg->imm == -1, "Store negative imm=-1");
    }
    check(!wuwacp::decode_32(encode_s(0, 9, 8, 0b100u, 0x23u)).has_value(),
          "Store rejects funct3=100");
}

void test_rv64i_alu_and_word_ops() {
    // Known RV64I ADDI x1, x2, -1 -> 0xFFF10093
    {
        const auto inst = wuwacp::decode_32(0xFFF10093u);
        check(inst && inst->opcode == Opcode::Addi &&
              inst->rd == 1 && inst->rs1 == 2 && inst->imm == -1,
              "ADDI known encoding 0xFFF10093");
    }

    // OP-IMM arithmetic
    check(wuwacp::decode_32(encode_i(-5, 3, 0b010u, 4, 0x13u))->opcode == Opcode::Slti, "SLTI");
    check(wuwacp::decode_32(encode_i(10, 3, 0b011u, 4, 0x13u))->opcode == Opcode::Sltiu, "SLTIU");
    check(wuwacp::decode_32(encode_i(0x55, 3, 0b100u, 4, 0x13u))->opcode == Opcode::Xori, "XORI");
    check(wuwacp::decode_32(encode_i(0xAA, 3, 0b110u, 4, 0x13u))->opcode == Opcode::Ori, "ORI");
    check(wuwacp::decode_32(encode_i(-1, 3, 0b111u, 4, 0x13u))->opcode == Opcode::Andi, "ANDI");

    // 6-bit RV64I shift immediates (shamt = 63)
    {
        const auto slli = wuwacp::decode_32(encode_i(63, 5, 0b001u, 6, 0x13u));
        const auto srli = wuwacp::decode_32(encode_i(63, 5, 0b101u, 6, 0x13u));
        const auto srai = wuwacp::decode_32(encode_i((0b010000 << 6) | 63, 5, 0b101u, 6, 0x13u));
        check(slli && slli->opcode == Opcode::Slli && slli->imm == 63, "SLLI shamt=63");
        check(srli && srli->opcode == Opcode::Srli && srli->imm == 63, "SRLI shamt=63");
        check(srai && srai->opcode == Opcode::Srai && srai->imm == 63, "SRAI shamt=63");
        check(!wuwacp::decode_32(encode_i((0b010000 << 6) | 1, 5, 0b001u, 6, 0x13u)).has_value(),
              "SLLI rejects non-zero funct6");
        check(!wuwacp::decode_32(encode_i((0b000001 << 6) | 1, 5, 0b101u, 6, 0x13u)).has_value(),
              "SRLI/SRAI rejects invalid funct6");
    }

    // OP-IMM-32 (RV64I word immediate ops)
    {
        const auto addiw = wuwacp::decode_32(encode_i(-100, 1, 0b000u, 2, 0x1Bu));
        const auto slliw = wuwacp::decode_32(encode_i(31, 1, 0b001u, 2, 0x1Bu));
        const auto srliw = wuwacp::decode_32(encode_i(31, 1, 0b101u, 2, 0x1Bu));
        const auto sraiw = wuwacp::decode_32(encode_i((0b0100000 << 5) | 31, 1, 0b101u, 2, 0x1Bu));
        check(addiw && addiw->opcode == Opcode::Addiw && addiw->imm == -100, "ADDIW");
        check(slliw && slliw->opcode == Opcode::Slliw && slliw->imm == 31, "SLLIW shamt=31");
        check(srliw && srliw->opcode == Opcode::Srliw && srliw->imm == 31, "SRLIW shamt=31");
        check(sraiw && sraiw->opcode == Opcode::Sraiw && sraiw->imm == 31, "SRAIW shamt=31");

        // Bit 25 == 1 in SLLIW/SRLIW/SRAIW is illegal in RV64I
        check(!wuwacp::decode_32(encode_i(32, 1, 0b001u, 2, 0x1Bu)).has_value(),
              "SLLIW rejects bit 25 set (shamt >= 32)");
        check(!wuwacp::decode_32(encode_i(32, 1, 0b101u, 2, 0x1Bu)).has_value(),
              "SRLIW rejects bit 25 set");
        check(!wuwacp::decode_32(encode_i((0b0100001 << 5) | 1, 1, 0b101u, 2, 0x1Bu)).has_value(),
              "SRAIW rejects bit 25 set");
    }

    // OP (RV64I register-register)
    check(wuwacp::decode_32(encode_r(0x00, 3, 2, 0b000, 1, 0x33))->opcode == Opcode::Add, "ADD");
    check(wuwacp::decode_32(encode_r(0x20, 3, 2, 0b000, 1, 0x33))->opcode == Opcode::Sub, "SUB");
    check(wuwacp::decode_32(encode_r(0x00, 3, 2, 0b001, 1, 0x33))->opcode == Opcode::Sll, "SLL");
    check(wuwacp::decode_32(encode_r(0x00, 3, 2, 0b010, 1, 0x33))->opcode == Opcode::Slt, "SLT");
    check(wuwacp::decode_32(encode_r(0x00, 3, 2, 0b011, 1, 0x33))->opcode == Opcode::Sltu, "SLTU");
    check(wuwacp::decode_32(encode_r(0x00, 3, 2, 0b100, 1, 0x33))->opcode == Opcode::Xor, "XOR");
    check(wuwacp::decode_32(encode_r(0x00, 3, 2, 0b101, 1, 0x33))->opcode == Opcode::Srl, "SRL");
    check(wuwacp::decode_32(encode_r(0x20, 3, 2, 0b101, 1, 0x33))->opcode == Opcode::Sra, "SRA");
    check(wuwacp::decode_32(encode_r(0x00, 3, 2, 0b110, 1, 0x33))->opcode == Opcode::Or, "OR");
    check(wuwacp::decode_32(encode_r(0x00, 3, 2, 0b111, 1, 0x33))->opcode == Opcode::And, "AND");
    check(!wuwacp::decode_32(encode_r(0x20, 3, 2, 0b001, 1, 0x33)).has_value(),
          "OP rejects funct7=0x20 with funct3=001");

    // OP-32 (RV64I word register-register)
    check(wuwacp::decode_32(encode_r(0x00, 3, 2, 0b000, 1, 0x3B))->opcode == Opcode::Addw, "ADDW");
    check(wuwacp::decode_32(encode_r(0x20, 3, 2, 0b000, 1, 0x3B))->opcode == Opcode::Subw, "SUBW");
    check(wuwacp::decode_32(encode_r(0x00, 3, 2, 0b001, 1, 0x3B))->opcode == Opcode::Sllw, "SLLW");
    check(wuwacp::decode_32(encode_r(0x00, 3, 2, 0b101, 1, 0x3B))->opcode == Opcode::Srlw, "SRLW");
    check(wuwacp::decode_32(encode_r(0x20, 3, 2, 0b101, 1, 0x3B))->opcode == Opcode::Sraw, "SRAW");
    check(!wuwacp::decode_32(encode_r(0x00, 3, 2, 0b010, 1, 0x3B)).has_value(),
          "OP-32 rejects invalid funct3=010");
}

void test_m_extension() {
    const Opcode m64[] = {
        Opcode::Mul, Opcode::Mulh, Opcode::Mulhsu, Opcode::Mulhu,
        Opcode::Div, Opcode::Divu, Opcode::Rem, Opcode::Remu,
    };
    for (std::uint32_t f3 = 0; f3 < 8; ++f3) {
        const auto inst = wuwacp::decode_32(encode_r(0x01, 6, 5, f3, 4, 0x33));
        check(inst && inst->opcode == m64[f3] &&
              inst->rd == 4 && inst->rs1 == 5 && inst->rs2 == 6,
              "M64 decode");
    }

    check(wuwacp::decode_32(encode_r(0x01, 6, 5, 0b000, 4, 0x3B))->opcode == Opcode::Mulw, "MULW");
    check(wuwacp::decode_32(encode_r(0x01, 6, 5, 0b100, 4, 0x3B))->opcode == Opcode::Divw, "DIVW");
    check(wuwacp::decode_32(encode_r(0x01, 6, 5, 0b101, 4, 0x3B))->opcode == Opcode::Divuw, "DIVUW");
    check(wuwacp::decode_32(encode_r(0x01, 6, 5, 0b110, 4, 0x3B))->opcode == Opcode::Remw, "REMW");
    check(wuwacp::decode_32(encode_r(0x01, 6, 5, 0b111, 4, 0x3B))->opcode == Opcode::Remuw, "REMUW");
    check(!wuwacp::decode_32(encode_r(0x01, 6, 5, 0b001, 4, 0x3B)).has_value(),
          "M32 rejects invalid funct3=001");
}

void test_a_extension() {
    const auto encode_amo = [](std::uint32_t funct5, bool aq, bool rl,
                               std::uint32_t rs2, std::uint32_t rs1,
                               std::uint32_t funct3, std::uint32_t rd) {
        const std::uint32_t funct7 =
            (funct5 << 2) | (aq ? 0b10u : 0u) | (rl ? 0b01u : 0u);
        return encode_r(funct7, rs2, rs1, funct3, rd, 0x2Fu);
    };

    // LR.W / LR.D require rs2 == 0
    {
        const auto lrw = wuwacp::decode_32(encode_amo(0b00010, true, false, 0, 10, 0b010, 11));
        const auto lrd = wuwacp::decode_32(encode_amo(0b00010, false, true, 0, 10, 0b011, 11));
        check(lrw && lrw->opcode == Opcode::LrW && lrw->acquire && !lrw->release, "LR.W aq");
        check(lrd && lrd->opcode == Opcode::LrD && !lrd->acquire && lrd->release, "LR.D rl");
        check(!wuwacp::decode_32(encode_amo(0b00010, false, false, 1, 10, 0b010, 11)).has_value(),
              "LR.W rejects non-zero rs2");
        check(!wuwacp::decode_32(encode_amo(0b00010, false, false, 2, 10, 0b011, 11)).has_value(),
              "LR.D rejects non-zero rs2");
    }

    struct AmoCase {
        std::uint32_t funct5;
        Opcode w;
        Opcode d;
    };
    const AmoCase amo_cases[] = {
        {0b00011, Opcode::ScW,      Opcode::ScD},
        {0b00001, Opcode::AmoSwapW, Opcode::AmoSwapD},
        {0b00000, Opcode::AmoAddW,  Opcode::AmoAddD},
        {0b00100, Opcode::AmoXorW,  Opcode::AmoXorD},
        {0b01100, Opcode::AmoAndW,  Opcode::AmoAndD},
        {0b01000, Opcode::AmoOrW,   Opcode::AmoOrD},
        {0b10000, Opcode::AmoMinW,  Opcode::AmoMinD},
        {0b10100, Opcode::AmoMaxW,  Opcode::AmoMaxD},
        {0b11000, Opcode::AmoMinuW, Opcode::AmoMinuD},
        {0b11100, Opcode::AmoMaxuW, Opcode::AmoMaxuD},
    };
    for (const auto& c : amo_cases) {
        const auto iw = wuwacp::decode_32(encode_amo(c.funct5, true, true, 7, 8, 0b010, 9));
        const auto id = wuwacp::decode_32(encode_amo(c.funct5, false, false, 7, 8, 0b011, 9));
        check(iw && iw->opcode == c.w && iw->acquire && iw->release &&
              iw->rd == 9 && iw->rs1 == 8 && iw->rs2 == 7,
              "AMO.W decode");
        check(id && id->opcode == c.d && !id->acquire && !id->release,
              "AMO.D decode");
    }

    check(!wuwacp::decode_32(encode_amo(0b00000, false, false, 1, 2, 0b001, 3)).has_value(),
          "AMO rejects invalid funct3=001");
    check(!wuwacp::decode_32(encode_amo(0b11111, false, false, 1, 2, 0b011, 3)).has_value(),
          "AMO rejects invalid funct5");
}

void test_fence_zicsr_and_system() {
    // FENCE rw, rw (0x0330000F)
    {
        const auto fence = wuwacp::decode_32(0x0330000Fu);
        check(fence && fence->opcode == Opcode::Fence &&
              fence->fence_pred == 0b0011 && fence->fence_succ == 0b0011,
              "FENCE rw, rw");
    }
    // FENCE.I (0x0000100F)
    {
        const auto fencei = wuwacp::decode_32(0x0000100Fu);
        check(fencei && fencei->opcode == Opcode::FenceI, "FENCE.I");
    }
    check(!wuwacp::decode_32(0x0000200Fu).has_value(), "MISC-MEM rejects funct3=010");

    // Privileged SYSTEM instructions
    check(wuwacp::decode_32(0x00000073u)->opcode == Opcode::Ecall, "ECALL");
    check(wuwacp::decode_32(0x00100073u)->opcode == Opcode::Ebreak, "EBREAK");
    check(wuwacp::decode_32(0x30200073u)->opcode == Opcode::Mret, "MRET");
    check(wuwacp::decode_32(0x10200073u)->opcode == Opcode::Sret, "SRET");
    check(wuwacp::decode_32(0x10500073u)->opcode == Opcode::Wfi, "WFI");

    // ECALL with non-zero rd is illegal
    check(!wuwacp::decode_32(0x000000F3u).has_value(), "ECALL with rd!=0 illegal");

    // SFENCE.VMA x5, x6
    {
        const auto sfence = wuwacp::decode_32(encode_r(0b0001001, 6, 5, 0b000, 0, 0x73u));
        check(sfence && sfence->opcode == Opcode::SfenceVma &&
              sfence->rs1 == 5 && sfence->rs2 == 6,
              "SFENCE.VMA");
        check(!wuwacp::decode_32(encode_r(0b0001001, 6, 5, 0b000, 1, 0x73u)).has_value(),
              "SFENCE.VMA rejects non-zero rd");
    }

    // Zicsr register variants (satp = 0x180)
    {
        const auto rw = wuwacp::decode_32(encode_i(0x180, 10, 0b001u, 11, 0x73u));
        const auto rs = wuwacp::decode_32(encode_i(0x300, 10, 0b010u, 11, 0x73u));
        const auto rc = wuwacp::decode_32(encode_i(0xFFF, 10, 0b011u, 11, 0x73u));
        check(rw && rw->opcode == Opcode::Csrrw && rw->csr == 0x180 && rw->rd == 11 && rw->rs1 == 10,
              "CSRRW");
        check(rs && rs->opcode == Opcode::Csrrs && rs->csr == 0x300, "CSRRS");
        check(rc && rc->opcode == Opcode::Csrrc && rc->csr == 0xFFF, "CSRRC");
    }

    // Zicsr immediate variants (uimm = 31)
    {
        const auto rwi = wuwacp::decode_32(encode_i(0x304, 31, 0b101u, 12, 0x73u));
        const auto rsi = wuwacp::decode_32(encode_i(0x304, 15, 0b110u, 12, 0x73u));
        const auto rci = wuwacp::decode_32(encode_i(0x304, 0, 0b111u, 12, 0x73u));
        check(rwi && rwi->opcode == Opcode::Csrrwi && rwi->csr == 0x304 &&
              rwi->rd == 12 && rwi->rs1 == 0 && rwi->imm == 31, "CSRRWI");
        check(rsi && rsi->opcode == Opcode::Csrrsi && rsi->imm == 15, "CSRRSI");
        check(rci && rci->opcode == Opcode::Csrrci && rci->imm == 0, "CSRRCI");
        check(!wuwacp::decode_32(encode_i(0x304, 0, 0b100u, 12, 0x73u)).has_value(),
              "SYSTEM rejects funct3=100");
    }
}

void test_rvc_compressed() {
    // Illegal all-zero instruction (0x0000)
    check(wuwacp::is_compressed_instruction(0x0000u), "0x0000 low bits are compressed");
    check(!wuwacp::decode_16(0x0000u).has_value(), "0x0000 is illegal");
    check(!wuwacp::decode(0x00000000u).has_value(), "decode(0) is illegal");

    // Quadrant 0: C.ADDI4SPN x8, x2, 1020 -> funct3=000, nzuimm=0x3FC (bits[12:5]=0xFF), rd'=0, op=00
    {
        const auto inst = wuwacp::decode_16(0x1FE0u);
        check(inst && inst->opcode == Opcode::Addi && inst->length == 2 &&
              inst->rd == 8 && inst->rs1 == 2 && inst->imm == 1020,
              "C.ADDI4SPN max nzuimm=1020");
    }
    // C.ADDI4SPN x9, x2, 4 -> nzuimm[2]=1 => bit 6 = 1, rd'=1 (bits[4:2]=001) => 0x0044
    {
        const auto inst = wuwacp::decode_16(0x0044u);
        check(inst && inst->opcode == Opcode::Addi &&
              inst->rd == 9 && inst->rs1 == 2 && inst->imm == 4,
              "C.ADDI4SPN min nzuimm=4");
    }

    // C.LW x9, 124(x10): funct3=010, uimm[5:3]=111(12:10), rs1'=2(9:7), uimm[2]=1(6), uimm[6]=1(5), rd'=1(4:2), op=00
    {
        const std::uint16_t raw = (0b010u << 13) | (0b111u << 10) | (2u << 7) | (1u << 6) | (1u << 5) | (1u << 2) | 0b00u;
        const auto inst = wuwacp::decode_16(raw);
        check(inst && inst->opcode == Opcode::Lw && inst->rd == 9 &&
              inst->rs1 == 10 && inst->imm == 124 && inst->length == 2,
              "C.LW max offset=124");
    }

    // C.LD x15, 248(x8): funct3=011, uimm[5:3]=111(12:10), rs1'=0, uimm[7:6]=11(6:5), rd'=7, op=00
    {
        const std::uint16_t raw = (0b011u << 13) | (0b111u << 10) | (0u << 7) | (0b11u << 5) | (7u << 2) | 0b00u;
        const auto inst = wuwacp::decode_16(raw);
        check(inst && inst->opcode == Opcode::Ld && inst->rd == 15 &&
              inst->rs1 == 8 && inst->imm == 248,
              "C.LD max offset=248");
    }

    // C.SW / C.SD
    {
        const std::uint16_t sw_raw = (0b110u << 13) | (0b001u << 10) | (3u << 7) | (1u << 6) | (0u << 5) | (4u << 2) | 0b00u;
        const auto sw = wuwacp::decode_16(sw_raw);
        check(sw && sw->opcode == Opcode::Sw && sw->rs1 == 11 && sw->rs2 == 12 && sw->imm == 12,
              "C.SW offset=12");

        const std::uint16_t sd_raw = (0b111u << 13) | (0b010u << 10) | (1u << 7) | (0b01u << 5) | (2u << 2) | 0b00u;
        const auto sd = wuwacp::decode_16(sd_raw);
        check(sd && sd->opcode == Opcode::Sd && sd->rs1 == 9 && sd->rs2 == 10 && sd->imm == 80,
              "C.SD offset=80");
    }

    // Q0 unsupported F/D and reserved
    check(!wuwacp::decode_16(0x2000u).has_value(), "C.FLD unsupported in RV64IMAC");
    check(!wuwacp::decode_16(0x8000u).has_value(), "Q0 funct3=100 reserved");
    check(!wuwacp::decode_16(0xA000u).has_value(), "C.FSD unsupported in RV64IMAC");

    // Quadrant 1: C.NOP (0x0001), C.ADDI x1, -1 (0x10FD)
    {
        const auto nop = wuwacp::decode_16(0x0001u);
        check(nop && nop->opcode == Opcode::Addi && nop->rd == 0 && nop->rs1 == 0 && nop->imm == 0,
              "C.NOP");
        const auto addi = wuwacp::decode_16(0x10FDu);
        check(addi && addi->opcode == Opcode::Addi && addi->rd == 1 && addi->rs1 == 1 && addi->imm == -1,
              "C.ADDI x1, -1");
    }

    // C.ADDIW (RV64C): valid with imm=0 (SEXT.W), illegal with rd=0
    {
        const auto sextw = wuwacp::decode_16(0x2501u); // C.ADDIW x10, 0
        check(sextw && sextw->opcode == Opcode::Addiw && sextw->rd == 10 && sextw->rs1 == 10 && sextw->imm == 0,
              "C.ADDIW x10, 0");
        check(!wuwacp::decode_16(0x2005u).has_value(), "C.ADDIW rejects rd=0");
    }

    // C.LI x5, -32 -> funct3=010, imm[5]=1(bit 12), rd=5, imm[4:0]=0, op=01
    {
        const std::uint16_t raw = (0b010u << 13) | (1u << 12) | (5u << 7) | 0b01u;
        const auto inst = wuwacp::decode_16(raw);
        check(inst && inst->opcode == Opcode::Addi && inst->rd == 5 && inst->rs1 == 0 && inst->imm == -32,
              "C.LI x5, -32");
    }

    // C.ADDI16SP x2, -512 (nzimm[9]=1 -> bit 12=1, rd=2, op=01 => 0x7101)
    {
        const auto inst = wuwacp::decode_16(0x7101u);
        check(inst && inst->opcode == Opcode::Addi && inst->rd == 2 && inst->rs1 == 2 && inst->imm == -512,
              "C.ADDI16SP -512");
        check(!wuwacp::decode_16(0x6101u).has_value(), "C.ADDI16SP rejects nzimm=0");
    }

    // C.LUI x3, -1 (sign-extended from 18 bits -> -4096)
    {
        const std::uint16_t raw = (0b011u << 13) | (1u << 12) | (3u << 7) | (0x1Fu << 2) | 0b01u;
        const auto inst = wuwacp::decode_16(raw);
        check(inst && inst->opcode == Opcode::Lui && inst->rd == 3 && inst->imm == -4096,
              "C.LUI negative sign-extension");
        // C.LUI HINT (rd=0, nzimm!=0) is valid
        const std::uint16_t hint = (0b011u << 13) | (0u << 7) | (1u << 2) | 0b01u;
        check(wuwacp::decode_16(hint).has_value(), "C.LUI rd=0 nzimm!=0 HINT is valid");
        // C.LUI nzimm==0 is reserved/illegal
        const std::uint16_t illegal = (0b011u << 13) | (3u << 7) | 0b01u;
        check(!wuwacp::decode_16(illegal).has_value(), "C.LUI rejects nzimm=0");
    }

    // Q1 MISC-ALU: C.SRLI, C.SRAI, C.ANDI, C.SUB/XOR/OR/AND/SUBW/ADDW
    {
        // C.SRLI x8, 33 -> funct3=100, bit12=1, sub_op=00, rd'=0, shamt[4:0]=1, op=01
        const std::uint16_t srli = (0b100u << 13) | (1u << 12) | (0b00u << 10) | (0u << 7) | (1u << 2) | 0b01u;
        const auto d_srli = wuwacp::decode_16(srli);
        check(d_srli && d_srli->opcode == Opcode::Srli && d_srli->rd == 8 && d_srli->imm == 33,
              "C.SRLI 6-bit shamt=33");

        const std::uint16_t srai = (0b100u << 13) | (1u << 12) | (0b01u << 10) | (2u << 7) | (31u << 2) | 0b01u;
        const auto d_srai = wuwacp::decode_16(srai);
        check(d_srai && d_srai->opcode == Opcode::Srai && d_srai->rd == 10 && d_srai->imm == 63,
              "C.SRAI 6-bit shamt=63");

        const std::uint16_t andi = (0b100u << 13) | (1u << 12) | (0b10u << 10) | (1u << 7) | (0x1Fu << 2) | 0b01u;
        const auto d_andi = wuwacp::decode_16(andi);
        check(d_andi && d_andi->opcode == Opcode::Andi && d_andi->rd == 9 && d_andi->imm == -1,
              "C.ANDI -1");

        const auto mk_ca = [](std::uint16_t bit12, std::uint16_t f2) -> std::uint16_t {
            return static_cast<std::uint16_t>((0b100u << 13) | (bit12 << 12) |
                                              (0b11u << 10) | (1u << 7) | (f2 << 5) | (2u << 2) | 0b01u);
        };
        check(wuwacp::decode_16(mk_ca(0, 0))->opcode == Opcode::Sub, "C.SUB");
        check(wuwacp::decode_16(mk_ca(0, 1))->opcode == Opcode::Xor, "C.XOR");
        check(wuwacp::decode_16(mk_ca(0, 2))->opcode == Opcode::Or, "C.OR");
        check(wuwacp::decode_16(mk_ca(0, 3))->opcode == Opcode::And, "C.AND");
        check(wuwacp::decode_16(mk_ca(1, 0))->opcode == Opcode::Subw, "C.SUBW");
        check(wuwacp::decode_16(mk_ca(1, 1))->opcode == Opcode::Addw, "C.ADDW");
        check(!wuwacp::decode_16(mk_ca(1, 2)).has_value(), "CA bit12=1 funct2=10 reserved");
        check(!wuwacp::decode_16(mk_ca(1, 3)).has_value(), "CA bit12=1 funct2=11 reserved");
    }

    // C.J -2 (all offset bits = 1 -> 0xBFFD) and C.J +2 (offset[1]=1 -> bit 3 = 1 -> 0xA009)
    {
        const auto neg = wuwacp::decode_16(0xBFFDu);
        const auto pos = wuwacp::decode_16(0xA009u);
        check(neg && neg->opcode == Opcode::Jal && neg->rd == 0 && neg->imm == -2, "C.J -2");
        check(pos && pos->opcode == Opcode::Jal && pos->rd == 0 && pos->imm == 2, "C.J +2");
    }

    // C.BEQZ x8, -2 (all offset bits=1, rs1'=0 -> 0xDC7D) and C.BNEZ x15, +254
    {
        const auto beqz = wuwacp::decode_16(0xDC7Du);
        check(beqz && beqz->opcode == Opcode::Beq && beqz->rs1 == 8 && beqz->rs2 == 0 && beqz->imm == -2,
              "C.BEQZ -2");
        // +254 = 0b0_1111_1110 -> bit12=0, bits[11:10]=11, rs1'=7, bits[6:2]=11111, op=01
        const std::uint16_t bnez_raw = (0b111u << 13) | (0u << 12) | (0b11u << 10) | (7u << 7) | (0x1Fu << 2) | 0b01u;
        const auto bnez = wuwacp::decode_16(bnez_raw);
        check(bnez && bnez->opcode == Opcode::Bne && bnez->rs1 == 15 && bnez->rs2 == 0 && bnez->imm == 254,
              "C.BNEZ +254");
    }

    // Quadrant 2: C.SLLI, C.LWSP, C.LDSP, C.JR, C.MV, C.EBREAK, C.JALR, C.ADD, C.SWSP, C.SDSP
    {
        // C.SLLI x10, 63 -> funct3=000, bit12=1, rd=10, shamt[4:0]=31, op=10
        const std::uint16_t slli = (0b000u << 13) | (1u << 12) | (10u << 7) | (31u << 2) | 0b10u;
        const auto d_slli = wuwacp::decode_16(slli);
        check(d_slli && d_slli->opcode == Opcode::Slli && d_slli->rd == 10 && d_slli->imm == 63,
              "C.SLLI 6-bit shamt=63");

        // C.LWSP x1, 252(x2)
        const std::uint16_t lwsp = (0b010u << 13) | (1u << 12) | (1u << 7) | (0x1Fu << 2) | 0b10u;
        const auto d_lwsp = wuwacp::decode_16(lwsp);
        check(d_lwsp && d_lwsp->opcode == Opcode::Lw && d_lwsp->rd == 1 && d_lwsp->rs1 == 2 && d_lwsp->imm == 252,
              "C.LWSP max offset=252");
        check(!wuwacp::decode_16(0x4002u).has_value(), "C.LWSP rejects rd=0");

        // C.LDSP x1, 504(x2)
        const std::uint16_t ldsp = (0b011u << 13) | (1u << 12) | (1u << 7) | (0x1Fu << 2) | 0b10u;
        const auto d_ldsp = wuwacp::decode_16(ldsp);
        check(d_ldsp && d_ldsp->opcode == Opcode::Ld && d_ldsp->rd == 1 && d_ldsp->rs1 == 2 && d_ldsp->imm == 504,
              "C.LDSP max offset=504");
        check(!wuwacp::decode_16(0x6002u).has_value(), "C.LDSP rejects rd=0");

        // C.JR x1 (0x8082 = C.RET), illegal C.JR x0 (0x8002)
        const auto jr = wuwacp::decode_16(0x8082u);
        check(jr && jr->opcode == Opcode::Jalr && jr->rd == 0 && jr->rs1 == 1 && jr->imm == 0,
              "C.JR x1");
        check(!wuwacp::decode_16(0x8002u).has_value(), "C.JR rejects rs1=0");

        // C.MV x10, x11
        const std::uint16_t mv = (0b100u << 13) | (0u << 12) | (10u << 7) | (11u << 2) | 0b10u;
        const auto d_mv = wuwacp::decode_16(mv);
        check(d_mv && d_mv->opcode == Opcode::Add && d_mv->rd == 10 && d_mv->rs1 == 0 && d_mv->rs2 == 11,
              "C.MV");

        // C.EBREAK (0x9002)
        const auto ebreak = wuwacp::decode_16(0x9002u);
        check(ebreak && ebreak->opcode == Opcode::Ebreak && ebreak->length == 2,
              "C.EBREAK");

        // C.JALR x5 -> JALR x1, 0(x5)
        const std::uint16_t jalr = (0b100u << 13) | (1u << 12) | (5u << 7) | (0u << 2) | 0b10u;
        const auto d_jalr = wuwacp::decode_16(jalr);
        check(d_jalr && d_jalr->opcode == Opcode::Jalr && d_jalr->rd == 1 && d_jalr->rs1 == 5 && d_jalr->imm == 0,
              "C.JALR");

        // C.ADD x5, x6
        const std::uint16_t cadd = (0b100u << 13) | (1u << 12) | (5u << 7) | (6u << 2) | 0b10u;
        const auto d_cadd = wuwacp::decode_16(cadd);
        check(d_cadd && d_cadd->opcode == Opcode::Add && d_cadd->rd == 5 && d_cadd->rs1 == 5 && d_cadd->rs2 == 6,
              "C.ADD");

        // C.SWSP x1, 252(x2) and C.SDSP x1, 504(x2)
        const std::uint16_t swsp = (0b110u << 13) | (0x3Fu << 7) | (1u << 2) | 0b10u;
        const auto d_swsp = wuwacp::decode_16(swsp);
        check(d_swsp && d_swsp->opcode == Opcode::Sw && d_swsp->rs1 == 2 && d_swsp->rs2 == 1 && d_swsp->imm == 252,
              "C.SWSP max offset=252");

        const std::uint16_t sdsp = (0b111u << 13) | (0x3Fu << 7) | (1u << 2) | 0b10u;
        const auto d_sdsp = wuwacp::decode_16(sdsp);
        check(d_sdsp && d_sdsp->opcode == Opcode::Sd && d_sdsp->rs1 == 2 && d_sdsp->rs2 == 1 && d_sdsp->imm == 504,
              "C.SDSP max offset=504");

    // C.ADDI4SPN single-bit-position checks: nzuimm[5:4|9:6|2|3] in inst[12:5]
    check(wuwacp::decode_16(static_cast<std::uint16_t>(1u << 6))->imm == 4,   "C.ADDI4SPN bit 6 -> +4");
    check(wuwacp::decode_16(static_cast<std::uint16_t>(1u << 5))->imm == 8,   "C.ADDI4SPN bit 5 -> +8");
    check(wuwacp::decode_16(static_cast<std::uint16_t>(1u << 11))->imm == 16, "C.ADDI4SPN bit 11 -> +16");
    check(wuwacp::decode_16(static_cast<std::uint16_t>(1u << 12))->imm == 32, "C.ADDI4SPN bit 12 -> +32");
    check(wuwacp::decode_16(static_cast<std::uint16_t>(1u << 7))->imm == 64,  "C.ADDI4SPN bit 7 -> +64");
    check(wuwacp::decode_16(static_cast<std::uint16_t>(1u << 10))->imm == 512,"C.ADDI4SPN bit 10 -> +512");

    // C.ADDI16SP single-bit-position checks: nzimm[9|4|6|8:7|5] in inst[12], inst[6:2]
    const auto addi16sp = [](std::uint16_t bit_pos) {
        return wuwacp::decode_16(static_cast<std::uint16_t>((0b011u << 13) | (2u << 7) | (1u << bit_pos) | 0b01u));
    };
    check(addi16sp(6)->imm == 16,   "C.ADDI16SP bit 6 -> +16");
    check(addi16sp(2)->imm == 32,   "C.ADDI16SP bit 2 -> +32");
    check(addi16sp(5)->imm == 64,   "C.ADDI16SP bit 5 -> +64");
    check(addi16sp(3)->imm == 128,  "C.ADDI16SP bit 3 -> +128");
    check(addi16sp(4)->imm == 256,  "C.ADDI16SP bit 4 -> +256");
    check(addi16sp(12)->imm == -512,"C.ADDI16SP bit 12 -> -512");

    // C.J single-bit-position checks: offset[11|4|9:8|10|6|7|3:1|5] in inst[12:2]
    const auto cj_bit = [](std::uint16_t bit_pos) {
        return wuwacp::decode_16(static_cast<std::uint16_t>((0b101u << 13) | (1u << bit_pos) | 0b01u));
    };
    check(cj_bit(3)->imm == 2,     "C.J bit 3 -> +2");
    check(cj_bit(4)->imm == 4,     "C.J bit 4 -> +4");
    check(cj_bit(5)->imm == 8,     "C.J bit 5 -> +8");
    check(cj_bit(11)->imm == 16,   "C.J bit 11 -> +16");
    check(cj_bit(2)->imm == 32,    "C.J bit 2 -> +32");
    check(cj_bit(7)->imm == 64,    "C.J bit 7 -> +64");
    check(cj_bit(6)->imm == 128,   "C.J bit 6 -> +128");
    check(cj_bit(9)->imm == 256,   "C.J bit 9 -> +256");
    check(cj_bit(10)->imm == 512,  "C.J bit 10 -> +512");
    check(cj_bit(8)->imm == 1024,  "C.J bit 8 -> +1024");
    check(cj_bit(12)->imm == -2048,"C.J bit 12 -> -2048");

    // C.BEQZ single-bit-position checks: offset[8|4:3] in inst[12:10], [7:6|2:1|5] in inst[6:2]
    const auto cbeqz_bit = [](std::uint16_t bit_pos) {
        return wuwacp::decode_16(static_cast<std::uint16_t>((0b110u << 13) | (1u << bit_pos) | 0b01u));
    };
    check(cbeqz_bit(3)->imm == 2,    "C.BEQZ bit 3 -> +2");
    check(cbeqz_bit(4)->imm == 4,    "C.BEQZ bit 4 -> +4");
    check(cbeqz_bit(10)->imm == 8,   "C.BEQZ bit 10 -> +8");
    check(cbeqz_bit(11)->imm == 16,  "C.BEQZ bit 11 -> +16");
    check(cbeqz_bit(2)->imm == 32,   "C.BEQZ bit 2 -> +32");
    check(cbeqz_bit(5)->imm == 64,   "C.BEQZ bit 5 -> +64");
    check(cbeqz_bit(6)->imm == 128,  "C.BEQZ bit 6 -> +128");
    check(cbeqz_bit(12)->imm == -256,"C.BEQZ bit 12 -> -256");

    // C.LWSP / C.LDSP / C.SWSP / C.SDSP bit-position checks
    check(wuwacp::decode_16(static_cast<std::uint16_t>((0b010u << 13) | (1u << 7) | (1u << 4) | 0b10u))->imm == 4,   "C.LWSP bit 4 -> +4");
    check(wuwacp::decode_16(static_cast<std::uint16_t>((0b010u << 13) | (1u << 7) | (1u << 12) | 0b10u))->imm == 32, "C.LWSP bit 12 -> +32");
    check(wuwacp::decode_16(static_cast<std::uint16_t>((0b010u << 13) | (1u << 7) | (1u << 2) | 0b10u))->imm == 64,  "C.LWSP bit 2 -> +64");
    check(wuwacp::decode_16(static_cast<std::uint16_t>((0b011u << 13) | (1u << 7) | (1u << 5) | 0b10u))->imm == 8,   "C.LDSP bit 5 -> +8");
    check(wuwacp::decode_16(static_cast<std::uint16_t>((0b011u << 13) | (1u << 7) | (1u << 12) | 0b10u))->imm == 32, "C.LDSP bit 12 -> +32");
    check(wuwacp::decode_16(static_cast<std::uint16_t>((0b011u << 13) | (1u << 7) | (1u << 2) | 0b10u))->imm == 64,  "C.LDSP bit 2 -> +64");
    check(wuwacp::decode_16(static_cast<std::uint16_t>((0b110u << 13) | (1u << 9) | 0b10u))->imm == 4,               "C.SWSP bit 9 -> +4");
    check(wuwacp::decode_16(static_cast<std::uint16_t>((0b110u << 13) | (1u << 7) | 0b10u))->imm == 64,              "C.SWSP bit 7 -> +64");
    check(wuwacp::decode_16(static_cast<std::uint16_t>((0b111u << 13) | (1u << 10) | 0b10u))->imm == 8,              "C.SDSP bit 10 -> +8");
    check(wuwacp::decode_16(static_cast<std::uint16_t>((0b111u << 13) | (1u << 7) | 0b10u))->imm == 64,              "C.SDSP bit 7 -> +64");

    // Unsupported F/D stack ops
    check(!wuwacp::decode_16(0x2082u).has_value(), "C.FLDSP unsupported");
    check(!wuwacp::decode_16(0xA082u).has_value(), "C.FSDSP unsupported");
    }
}

void test_dispatch_and_illegal_lengths() {
    // decode() ignores upper 16 bits when low 16 bits are compressed (e.g., two packed RVC instructions)
    {
        const auto inst = wuwacp::decode(0xDEAD0001u); // low 16 bits = C.NOP
        check(inst && inst->opcode == Opcode::Addi && inst->length == 2 && inst->raw == 0x0001u,
              "decode() dispatches compressed instruction using low 16 bits");
    }

    // decode() dispatches 32-bit instruction
    {
        const auto inst = wuwacp::decode(0x00000013u); // NOP = ADDI x0, x0, 0
        check(inst && inst->opcode == Opcode::Addi && inst->length == 4,
              "decode() dispatches 32-bit NOP");
    }

    // Length encoding mismatches
    check(!wuwacp::decode_16(0x0013u).has_value(), "decode_16 rejects low bits 11");
    check(!wuwacp::decode_32(0x00000001u).has_value(), "decode_32 rejects compressed low bits");
    check(!wuwacp::decode_32(0x0000001Fu).has_value(), "decode_32 rejects >=48-bit encoding");
    check(!wuwacp::decode_32(0xFFFFFFFFu).has_value(), "decode_32 rejects all-ones");

    // opcode_name sanity check
    check(wuwacp::opcode_name(Opcode::Addi) == "addi", "opcode_name(Addi)");
    check(wuwacp::opcode_name(Opcode::SfenceVma) == "sfence.vma", "opcode_name(SfenceVma)");
    check(wuwacp::opcode_name(Opcode::AmoMaxuD) == "amomaxu.d", "opcode_name(AmoMaxuD)");
}

} // namespace

int main() {
    test_rv64i_upper_and_jumps();
    test_rv64i_branches();
    test_rv64i_loads_and_stores();
    test_rv64i_alu_and_word_ops();
    test_m_extension();
    test_a_extension();
    test_fence_zicsr_and_system();
    test_rvc_compressed();
    test_dispatch_and_illegal_lengths();

    if (g_failures != 0) {
        std::cerr << "[FAIL] decoder_test finished with " << g_failures << " failure(s)\n";
        return 1;
    }

    std::cout << "[PASS] Decoder tests\n";
    return 0;
}

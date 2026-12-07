#include "wuwacp/cpu/hart.hpp"

#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

namespace {

int g_failures = 0;

void check(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        ++g_failures;
    }
}

using wuwacp::AccessType;
using wuwacp::ExceptionCode;
using wuwacp::Hart;
using wuwacp::MemoryError;
using wuwacp::MemoryInterface;
using wuwacp::MemoryResult;
using wuwacp::StepStatus;

// Bounds-checked little-endian test memory implementing MemoryInterface.
class FlatMemory final : public MemoryInterface {
public:
    FlatMemory(
        std::uint64_t base_address,
        std::size_t size_bytes,
        bool strict_alignment = false
    )
        : base_(base_address),
          data_(size_bytes, 0),
          strict_alignment_(strict_alignment) {}

    void set_strict_alignment(bool enabled) noexcept {
        strict_alignment_ = enabled;
    }

    void write_raw_u16(std::uint64_t address, std::uint16_t value) {
        const auto err = write_u16(address, value);
        check(err == MemoryError::None, "FlatMemory::write_raw_u16 setup");
    }

    void write_raw_u32(std::uint64_t address, std::uint32_t value) {
        const auto err = write_u32(address, value);
        check(err == MemoryError::None, "FlatMemory::write_raw_u32 setup");
    }

    MemoryResult<std::uint8_t> read_u8(
        std::uint64_t address,
        AccessType /*access_type*/
    ) override {
        return read_le<std::uint8_t>(address, 1);
    }

    MemoryResult<std::uint16_t> read_u16(
        std::uint64_t address,
        AccessType /*access_type*/
    ) override {
        return read_le<std::uint16_t>(address, 2);
    }

    MemoryResult<std::uint32_t> read_u32(
        std::uint64_t address,
        AccessType /*access_type*/
    ) override {
        return read_le<std::uint32_t>(address, 4);
    }

    MemoryResult<std::uint64_t> read_u64(
        std::uint64_t address,
        AccessType /*access_type*/
    ) override {
        return read_le<std::uint64_t>(address, 8);
    }

    MemoryError write_u8(std::uint64_t address, std::uint8_t value) override {
        return write_le<std::uint8_t>(address, 1, value);
    }

    MemoryError write_u16(std::uint64_t address, std::uint16_t value) override {
        return write_le<std::uint16_t>(address, 2, value);
    }

    MemoryError write_u32(std::uint64_t address, std::uint32_t value) override {
        return write_le<std::uint32_t>(address, 4, value);
    }

    MemoryError write_u64(std::uint64_t address, std::uint64_t value) override {
        return write_le<std::uint64_t>(address, 8, value);
    }

private:
    [[nodiscard]] MemoryError validate_range(
        std::uint64_t address,
        std::size_t width,
        std::size_t& out_offset
    ) const noexcept {
        if (strict_alignment_ && (address % width) != 0) {
            return MemoryError::Misaligned;
        }
        if (address < base_) {
            return MemoryError::AccessFault;
        }
        const std::uint64_t offset = address - base_;
        if (offset > data_.size() || width > data_.size() - offset) {
            return MemoryError::AccessFault;
        }
        out_offset = static_cast<std::size_t>(offset);
        return MemoryError::None;
    }

    template <typename T>
    MemoryResult<T> read_le(std::uint64_t address, std::size_t width) const noexcept {
        std::size_t offset = 0;
        if (const auto err = validate_range(address, width, offset);
            err != MemoryError::None) {
            return MemoryResult<T>::failure(err);
        }
        T value = 0;
        for (std::size_t i = 0; i < width; ++i) {
            value |= static_cast<T>(static_cast<std::uint64_t>(data_[offset + i]) << (i * 8u));
        }
        return MemoryResult<T>::success(value);
    }

    template <typename T>
    MemoryError write_le(std::uint64_t address, std::size_t width, T value) noexcept {
        std::size_t offset = 0;
        if (const auto err = validate_range(address, width, offset);
            err != MemoryError::None) {
            return err;
        }
        for (std::size_t i = 0; i < width; ++i) {
            data_[offset + i] = static_cast<std::uint8_t>((value >> (i * 8u)) & 0xFFu);
        }
        return MemoryError::None;
    }

    std::uint64_t base_ = 0;
    std::vector<std::uint8_t> data_;
    bool strict_alignment_ = false;
};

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

constexpr std::uint64_t kRamBase = 0x80000000ULL;

void test_alu_and_upper_imm() {
    FlatMemory mem(kRamBase, 256);
    Hart cpu;
    cpu.reset(kRamBase);

    const std::uint32_t prog[] = {
        encode_u(0x80000000u, 1, 0x37u),              // LUI x1, 0x80000 -> 0xFFFFFFFF80000000
        encode_u(0x00002000u, 2, 0x17u),              // AUIPC x2, 0x2000 -> 0x80000004 + 0x2000
        encode_i(-5, 0, 0b000u, 3, 0x13u),            // ADDI x3, x0, -5
        encode_i(-1, 3, 0b010u, 4, 0x13u),            // SLTI x4, x3, -1 -> 1 (-5 < -1)
        encode_i(-1, 3, 0b011u, 5, 0x13u),            // SLTIU x5, x3, -1 -> 1 (0xFFFF...FB < 0xFFFF...FF)
        encode_i(0x00F, 3, 0b111u, 6, 0x13u),         // ANDI x6, x3, 0xF -> 0xB
        encode_i(0x0F0, 6, 0b110u, 7, 0x13u),         // ORI x7, x6, 0xF0 -> 0xFB
        encode_i(-1, 7, 0b100u, 8, 0x13u),            // XORI x8, x7, -1 -> ~0xFB
        encode_i(40, 6, 0b001u, 9, 0x13u),            // SLLI x9, x6, 40 -> 0xB << 40
        encode_i(4, 9, 0b101u, 10, 0x13u),            // SRLI x10, x9, 4 -> 0xB << 36
        encode_i((0b010000 << 6) | 4, 1, 0b101u, 11, 0x13u), // SRAI x11, x1, 4 -> sign-extended
        encode_r(0x00, 6, 7, 0b000u, 12, 0x33u),      // ADD x12, x7, x6 -> 0x106
        encode_r(0x20, 7, 6, 0b000u, 13, 0x33u),      // SUB x13, x6, x7 -> -0xF0
        encode_r(0x00, 3, 6, 0b010u, 14, 0x33u),      // SLT x14, x6, x3 -> 0 (11 < -5 false)
        encode_r(0x00, 3, 6, 0b011u, 15, 0x33u),      // SLTU x15, x6, x3 -> 1 (11 < unsigned(-5))
        encode_i(123, 0, 0b000u, 0, 0x13u),           // ADDI x0, x0, 123 (x0 stays 0)
    };

    for (std::size_t i = 0; i < std::size(prog); ++i) {
        mem.write_raw_u32(kRamBase + i * 4, prog[i]);
    }
    for (std::size_t i = 0; i < std::size(prog); ++i) {
        const auto r = cpu.step(mem);
        check(r.retired(), "ALU instruction retires");
    }

    check(cpu.read_register(0) == 0ULL, "x0 remains zero after ADDI x0");
    check(cpu.read_register(1) == 0xFFFFFFFF80000000ULL, "LUI sign-extension");
    check(cpu.read_register(2) == 0x80002004ULL, "AUIPC adds current PC");
    check(cpu.read_register(3) == static_cast<std::uint64_t>(-5LL), "ADDI -5");
    check(cpu.read_register(4) == 1ULL, "SLTI signed comparison");
    check(cpu.read_register(5) == 1ULL, "SLTIU unsigned comparison with sign-extended imm");
    check(cpu.read_register(6) == 0xBULL, "ANDI");
    check(cpu.read_register(7) == 0xFBULL, "ORI");
    check(cpu.read_register(8) == ~0xFBULL, "XORI -1 bitwise NOT");
    check(cpu.read_register(9) == (0xBULL << 40), "SLLI 6-bit shift");
    check(cpu.read_register(10) == (0xBULL << 36), "SRLI 6-bit shift");
    check(cpu.read_register(11) == 0xFFFFFFFFF8000000ULL, "SRAI preserves sign bit");
    check(cpu.read_register(12) == 0x106ULL, "ADD");
    check(cpu.read_register(13) == static_cast<std::uint64_t>(-0xF0LL), "SUB wrapping");
    check(cpu.read_register(14) == 0ULL, "SLT signed");
    check(cpu.read_register(15) == 1ULL, "SLTU unsigned");
    check(cpu.pc() == kRamBase + std::size(prog) * 4, "PC advanced across ALU program");
}

void test_rv64_word_ops() {
    FlatMemory mem(kRamBase, 128);
    Hart cpu;
    cpu.reset(kRamBase);
    cpu.write_register(1, 0x000000007FFFFFFFULL);
    cpu.write_register(2, 0x000000FF80000000ULL); // upper 32 bits non-zero; low 32 bits = 0x80000000
    cpu.write_register(3, 36ULL);                 // low 5 bits = 4

    const std::uint32_t prog[] = {
        encode_i(1, 1, 0b000u, 4, 0x1Bu),                // ADDIW x4, x1, 1 -> 0xFFFFFFFF80000000
        encode_i(1, 1, 0b001u, 5, 0x1Bu),                // SLLIW x5, x1, 1 -> 0xFFFFFFFFFFFFFFFE
        encode_i(4, 2, 0b101u, 6, 0x1Bu),                // SRLIW x6, x2, 4 -> 0x08000000 (ignores upper 32)
        encode_i((0b0100000 << 5) | 4, 2, 0b101u, 7, 0x1Bu), // SRAIW x7, x2, 4 -> 0xFFFFFFFFF8000000
        encode_r(0x00, 1, 1, 0b000u, 8, 0x3Bu),          // ADDW x8, x1, x1 -> 0xFFFFFFFFFFFFFFFE
        encode_r(0x20, 1, 2, 0b000u, 9, 0x3Bu),          // SUBW x9, x2, x1 -> 0x0000000000000001
        encode_r(0x00, 3, 1, 0b001u, 10, 0x3Bu),         // SLLW x10, x1, x3 (shamt = 36 & 31 = 4) -> 0xFFFFFFFFFFFFFFF0
        encode_r(0x00, 3, 2, 0b101u, 11, 0x3Bu),         // SRLW x11, x2, x3 (shamt = 4) -> 0x08000000
        encode_r(0x20, 3, 2, 0b101u, 12, 0x3Bu),         // SRAW x12, x2, x3 (shamt = 4) -> 0xFFFFFFFFF8000000
    };

    for (std::size_t i = 0; i < std::size(prog); ++i) {
        mem.write_raw_u32(kRamBase + i * 4, prog[i]);
    }
    for (std::size_t i = 0; i < std::size(prog); ++i) {
        check(cpu.step(mem).retired(), "Word op retires");
    }

    check(cpu.read_register(4) == 0xFFFFFFFF80000000ULL, "ADDIW sign-extends 32-bit overflow");
    check(cpu.read_register(5) == 0xFFFFFFFFFFFFFFFEULL, "SLLIW sign-extends bit 31");
    check(cpu.read_register(6) == 0x0000000008000000ULL, "SRLIW ignores upper 32 bits");
    check(cpu.read_register(7) == 0xFFFFFFFFF8000000ULL, "SRAIW arithmetic 32-bit shift");
    check(cpu.read_register(8) == 0xFFFFFFFFFFFFFFFEULL, "ADDW");
    check(cpu.read_register(9) == 0x0000000000000001ULL, "SUBW");
    check(cpu.read_register(10) == 0xFFFFFFFFFFFFFFF0ULL, "SLLW masks shamt to 5 bits");
    check(cpu.read_register(11) == 0x0000000008000000ULL, "SRLW masks shamt to 5 bits");
    check(cpu.read_register(12) == 0xFFFFFFFFF8000000ULL, "SRAW masks shamt to 5 bits");
}

void test_loads_and_stores() {
    FlatMemory mem(kRamBase, 256);
    Hart cpu;
    cpu.reset(kRamBase);
    cpu.write_register(1, kRamBase + 64);
    cpu.write_register(2, 0x807F8001800080FFULL);

    const std::uint32_t prog[] = {
        encode_s(0, 2, 1, 0b011u, 0x23u),  // SD x2, 0(x1)
        encode_i(0, 1, 0b000u, 3, 0x03u),  // LB x3, 0(x1) -> 0xFF -> -1
        encode_i(0, 1, 0b100u, 4, 0x03u),  // LBU x4, 0(x1) -> 0xFF
        encode_i(0, 1, 0b001u, 5, 0x03u),  // LH x5, 0(x1) -> 0x80FF -> sign-extended
        encode_i(0, 1, 0b101u, 6, 0x03u),  // LHU x6, 0(x1) -> 0x80FF
        encode_i(0, 1, 0b010u, 7, 0x03u),  // LW x7, 0(x1) -> 0x800080FF -> sign-extended
        encode_i(0, 1, 0b110u, 8, 0x03u),  // LWU x8, 0(x1) -> 0x800080FF
        encode_i(0, 1, 0b011u, 9, 0x03u),  // LD x9, 0(x1) -> full 64-bit
        encode_s(8, 2, 1, 0b000u, 0x23u),  // SB x2, 8(x1) -> 0xFF
        encode_s(10, 2, 1, 0b001u, 0x23u), // SH x2, 10(x1) -> 0x80FF
        encode_s(12, 2, 1, 0b010u, 0x23u), // SW x2, 12(x1) -> 0x800080FF
    };

    for (std::size_t i = 0; i < std::size(prog); ++i) {
        mem.write_raw_u32(kRamBase + i * 4, prog[i]);
    }
    for (std::size_t i = 0; i < std::size(prog); ++i) {
        check(cpu.step(mem).retired(), "Load/Store retires");
    }

    check(cpu.read_register(3) == 0xFFFFFFFFFFFFFFFFULL, "LB sign-extension");
    check(cpu.read_register(4) == 0x00000000000000FFULL, "LBU zero-extension");
    check(cpu.read_register(5) == 0xFFFFFFFFFFFF80FFULL, "LH sign-extension");
    check(cpu.read_register(6) == 0x00000000000080FFULL, "LHU zero-extension");
    check(cpu.read_register(7) == 0xFFFFFFFF800080FFULL, "LW sign-extension");
    check(cpu.read_register(8) == 0x00000000800080FFULL, "LWU zero-extension");
    check(cpu.read_register(9) == 0x807F8001800080FFULL, "LD full 64-bit");
    check(mem.read_u8(kRamBase + 72, AccessType::Load).value == 0xFFu, "SB writes low byte");
    check(mem.read_u16(kRamBase + 74, AccessType::Load).value == 0x80FFu, "SH writes low halfword");
    check(mem.read_u32(kRamBase + 76, AccessType::Load).value == 0x800080FFu, "SW writes low word");
}

void test_branches_and_jumps() {
    FlatMemory mem(kRamBase, 256);
    Hart cpu;
    cpu.reset(kRamBase);
    cpu.write_register(1, static_cast<std::uint64_t>(-1LL));
    cpu.write_register(2, 1ULL);

    // 0x00: BLT x1, x2, +8 (taken: -1 < 1 -> 0x08)
    mem.write_raw_u32(kRamBase + 0x00, encode_b(8, 2, 1, 0b100u, 0x63u));
    // 0x08: BLTU x1, x2, +16 (not taken: 0xFFFF... < 1 is false -> 0x0C)
    mem.write_raw_u32(kRamBase + 0x08, encode_b(16, 2, 1, 0b110u, 0x63u));
    // 0x0C: JAL x5, +12 (x5 = 0x10, PC -> 0x18)
    mem.write_raw_u32(kRamBase + 0x0C, encode_j(12, 5, 0x6Fu));
    // 0x18: JALR x6, 1(x6) with x6 = kRamBase + 0x20 -> LSB cleared (0x20), x6 gets 0x1C
    mem.write_raw_u32(kRamBase + 0x18, encode_i(1, 6, 0b000u, 6, 0x67u));

    check(cpu.step(mem).retired() && cpu.pc() == kRamBase + 0x08, "BLT taken");
    check(cpu.step(mem).retired() && cpu.pc() == kRamBase + 0x0C, "BLTU not taken");
    check(cpu.step(mem).retired() &&
          cpu.pc() == kRamBase + 0x18 &&
          cpu.read_register(5) == kRamBase + 0x10, "JAL link and target");

    cpu.write_register(6, kRamBase + 0x20);
    check(cpu.step(mem).retired() &&
          cpu.pc() == kRamBase + 0x20 &&
          cpu.read_register(6) == kRamBase + 0x1C,
          "JALR clears target bit 0 and reads rs1 before overwriting rd==rs1");
}

void test_rvc_mixed_and_two_stage_fetch() {
    // 1. Mixed 16-bit and 32-bit instructions (32-bit starting on 2-byte boundary)
    {
        FlatMemory mem(kRamBase, 64);
        Hart cpu;
        cpu.reset(kRamBase);

        // 0x00 (16-bit): C.LI x10, 7 -> funct3=010, rd=10, imm=7, op=01
        const std::uint16_t c_li = static_cast<std::uint16_t>((0b010u << 13) | (10u << 7) | (7u << 2) | 0b01u);
        mem.write_raw_u16(kRamBase + 0x00, c_li);
        // 0x02 (32-bit across 4-byte boundary!): ADDI x10, x10, 5
        mem.write_raw_u32(kRamBase + 0x02, encode_i(5, 10, 0b000u, 10, 0x13u));
        // 0x06 (16-bit): C.JALR x11 -> x1 = 0x08, PC = x11
        const std::uint16_t c_jalr = static_cast<std::uint16_t>((0b100u << 13) | (1u << 12) | (11u << 7) | 0b10u);
        mem.write_raw_u16(kRamBase + 0x06, c_jalr);
        // 0x10 (16-bit): C.EBREAK (0x9002)
        mem.write_raw_u16(kRamBase + 0x10, 0x9002u);

        cpu.write_register(11, kRamBase + 0x10);

        const auto s1 = cpu.step(mem);
        check(s1.retired() && s1.instruction_length == 2 &&
              cpu.pc() == kRamBase + 0x02 && cpu.read_register(10) == 7,
              "C.LI retires with PC += 2");

        const auto s2 = cpu.step(mem);
        check(s2.retired() && s2.instruction_length == 4 &&
              cpu.pc() == kRamBase + 0x06 && cpu.read_register(10) == 12,
              "32-bit ADDI on 2-byte aligned PC retires with PC += 4");

        const auto s3 = cpu.step(mem);
        check(s3.retired() && s3.instruction_length == 2 &&
              cpu.pc() == kRamBase + 0x10 && cpu.read_register(1) == kRamBase + 0x08,
              "C.JALR writes PC + 2 into x1");

        const auto s4 = cpu.step(mem);
        check(s4.status == StepStatus::Trap && s4.trap &&
              s4.trap->cause == ExceptionCode::Breakpoint &&
              s4.trap->tval == kRamBase + 0x10 &&
              cpu.pc() == kRamBase + 0x10,
              "C.EBREAK traps with Breakpoint and preserves PC");
    }

    // 2. Two-stage fetch at end of memory boundary:
    //    16-bit instruction at last 2 bytes must NOT fault on PC + 2;
    //    32-bit instruction starting at last 2 bytes MUST fault with tval = PC + 2.
    {
        FlatMemory mem(kRamBase, 4);
        Hart cpu;

        // C.NOP (0x0001) at kRamBase + 2 (last 2 bytes of 4-byte RAM)
        mem.write_raw_u16(kRamBase + 2, 0x0001u);
        cpu.reset(kRamBase + 2);
        const auto ok_rvc = cpu.step(mem);
        check(ok_rvc.retired() && cpu.pc() == kRamBase + 4,
              "16-bit instruction at end of memory does not touch PC + 2");

        // Low halfword of 32-bit NOP (0x0013) at kRamBase + 2 -> needs PC + 2 (out of bounds!)
        mem.write_raw_u16(kRamBase + 2, 0x0013u);
        cpu.reset(kRamBase + 2);
        const auto split_fault = cpu.step(mem);
        check(split_fault.status == StepStatus::Trap && split_fault.trap &&
              split_fault.trap->cause == ExceptionCode::InstructionAccessFault &&
              split_fault.trap->tval == kRamBase + 4 &&
              cpu.pc() == kRamBase + 2,
              "32-bit fetch faulting on second halfword reports tval = PC + 2 and keeps PC");
    }
}

void test_traps_faults_and_fences() {
    FlatMemory mem(kRamBase, 64, /*strict_alignment=*/true);
    Hart cpu;

    // Misaligned PC (odd address)
    cpu.reset(kRamBase + 1);
    {
        const auto r = cpu.step(mem);
        check(r.status == StepStatus::Trap && r.trap &&
              r.trap->cause == ExceptionCode::InstructionAddressMisaligned &&
              r.trap->tval == kRamBase + 1 &&
              cpu.pc() == kRamBase + 1,
              "Odd PC raises InstructionAddressMisaligned");
    }

    // FENCE and FENCE.I retire cleanly
    mem.write_raw_u32(kRamBase + 0x00, 0x0330000Fu); // FENCE rw, rw
    mem.write_raw_u32(kRamBase + 0x04, 0x0000100Fu); // FENCE.I
    // ECALL
    mem.write_raw_u32(kRamBase + 0x08, 0x00000073u);
    // Illegal instruction (0x0000)
    mem.write_raw_u16(kRamBase + 0x0C, 0x0000u);
    // Unimplemented privileged MRET -> must trap, never skip
    mem.write_raw_u32(kRamBase + 0x10, 0x30200073u);
    // Misaligned LW x5, 1(x0) using x6 = kRamBase + 0x21
    mem.write_raw_u32(kRamBase + 0x14, encode_i(0, 6, 0b010u, 5, 0x03u));
    // Out-of-bounds SD x5, 0(x7) using x7 = 0x1000
    mem.write_raw_u32(kRamBase + 0x18, encode_s(0, 5, 7, 0b011u, 0x23u));

    cpu.reset(kRamBase);
    check(cpu.step(mem).retired() && cpu.pc() == kRamBase + 0x04, "FENCE retires");
    check(cpu.step(mem).retired() && cpu.pc() == kRamBase + 0x08, "FENCE.I retires");

    const auto ecall = cpu.step(mem);
    check(ecall.status == StepStatus::Trap && ecall.trap &&
          ecall.trap->cause == ExceptionCode::EnvironmentCallFromMMode &&
          ecall.trap->tval == 0 && cpu.pc() == kRamBase + 0x08,
          "ECALL traps with EnvironmentCallFromMMode");

    cpu.set_pc(kRamBase + 0x0C);
    const auto illegal = cpu.step(mem);
    check(illegal.status == StepStatus::Trap && illegal.trap &&
          illegal.trap->cause == ExceptionCode::IllegalInstruction &&
          illegal.trap->tval == 0 && cpu.pc() == kRamBase + 0x0C,
          "0x0000 traps with IllegalInstruction");

    cpu.set_pc(kRamBase + 0x10);
    const auto unimpl_mret = cpu.step(mem);
    check(unimpl_mret.status == StepStatus::Trap && unimpl_mret.trap &&
          unimpl_mret.trap->cause == ExceptionCode::IllegalInstruction &&
          cpu.pc() == kRamBase + 0x10,
          "Unimplemented MRET traps explicitly instead of skipping");

    cpu.write_register(5, 0xCAFEBABEULL);
    cpu.write_register(6, kRamBase + 0x21);
    cpu.set_pc(kRamBase + 0x14);
    const auto mis_load = cpu.step(mem);
    check(mis_load.status == StepStatus::Trap && mis_load.trap &&
          mis_load.trap->cause == ExceptionCode::LoadAddressMisaligned &&
          mis_load.trap->tval == kRamBase + 0x21 &&
          cpu.read_register(5) == 0xCAFEBABEULL &&
          cpu.pc() == kRamBase + 0x14,
          "Misaligned LW traps without modifying rd or PC");

    cpu.write_register(7, 0x1000ULL);
    cpu.set_pc(kRamBase + 0x18);
    const auto oob_store = cpu.step(mem);
    check(oob_store.status == StepStatus::Trap && oob_store.trap &&
          oob_store.trap->cause == ExceptionCode::StoreAmoAccessFault &&
          oob_store.trap->tval == 0x1000ULL &&
          cpu.pc() == kRamBase + 0x18,
          "Out-of-bounds SD traps with StoreAmoAccessFault");
}

void test_m_extension() {
    FlatMemory mem(kRamBase, 256);
    Hart cpu;
    cpu.reset(kRamBase);

    constexpr std::uint64_t kInt64Min = 0x8000000000000000ULL;
    constexpr std::uint64_t kAllOnes = 0xFFFFFFFFFFFFFFFFULL;
    constexpr std::uint64_t kInt32MinDirtyUpper = 0x000000AA80000000ULL;

    cpu.write_register(1, kInt64Min);
    cpu.write_register(2, kAllOnes);         // -1 signed, 2^64-1 unsigned
    cpu.write_register(3, 2ULL);
    cpu.write_register(4, 0ULL);             // zero divisor
    cpu.write_register(5, static_cast<std::uint64_t>(-17LL));
    cpu.write_register(6, 5ULL);
    cpu.write_register(7, kInt32MinDirtyUpper);

    const std::uint32_t prog[] = {
        encode_r(0x01, 6, 5, 0b000u, 8,  0x33u), // MUL x8, -17, 5 -> -85
        encode_r(0x01, 1, 1, 0b001u, 9,  0x33u), // MULH x9, INT64_MIN, INT64_MIN -> 0x4000...
        encode_r(0x01, 2, 1, 0b001u, 10, 0x33u), // MULH x10, INT64_MIN, -1 -> 0
        encode_r(0x01, 2, 2, 0b001u, 11, 0x33u), // MULH x11, -1, -1 -> 0
        encode_r(0x01, 3, 2, 0b010u, 12, 0x33u), // MULHSU x12, -1(s), 2(u) -> -1
        encode_r(0x01, 2, 1, 0b010u, 13, 0x33u), // MULHSU x13, INT64_MIN(s), ~0(u) -> INT64_MIN
        encode_r(0x01, 2, 2, 0b011u, 14, 0x33u), // MULHU x14, ~0, ~0 -> 0xFFFFFFFFFFFFFFFE
        encode_r(0x01, 6, 5, 0b100u, 15, 0x33u), // DIV x15, -17, 5 -> -3
        encode_r(0x01, 6, 5, 0b110u, 16, 0x33u), // REM x16, -17, 5 -> -2
        encode_r(0x01, 4, 5, 0b100u, 17, 0x33u), // DIV x17, -17, 0 -> -1
        encode_r(0x01, 4, 5, 0b101u, 18, 0x33u), // DIVU x18, -17, 0 -> ~0
        encode_r(0x01, 4, 5, 0b110u, 19, 0x33u), // REM x19, -17, 0 -> -17
        encode_r(0x01, 4, 5, 0b111u, 20, 0x33u), // REMU x20, -17, 0 -> -17
        encode_r(0x01, 2, 1, 0b100u, 21, 0x33u), // DIV x21, INT64_MIN, -1 -> INT64_MIN
        encode_r(0x01, 2, 1, 0b110u, 22, 0x33u), // REM x22, INT64_MIN, -1 -> 0
        encode_r(0x01, 3, 2, 0b101u, 23, 0x33u), // DIVU x23, ~0, 2 -> 0x7FFFFFFFFFFFFFFF
        encode_r(0x01, 3, 2, 0b111u, 24, 0x33u), // REMU x24, ~0, 2 -> 1
        encode_r(0x01, 3, 7, 0b000u, 25, 0x3Bu), // MULW x25, 0x80000000, 2 -> 0
        encode_r(0x01, 2, 7, 0b100u, 26, 0x3Bu), // DIVW x26, INT32_MIN, -1 -> 0xFFFFFFFF80000000
        encode_r(0x01, 2, 7, 0b110u, 27, 0x3Bu), // REMW x27, INT32_MIN, -1 -> 0
        encode_r(0x01, 4, 7, 0b101u, 28, 0x3Bu), // DIVUW x28, x7, 0 -> ~0
        encode_r(0x01, 4, 7, 0b111u, 29, 0x3Bu), // REMUW x29, x7, 0 -> 0xFFFFFFFF80000000
        encode_r(0x01, 3, 7, 0b101u, 30, 0x3Bu), // DIVUW x30, 0x80000000, 2 -> 0x40000000
        encode_r(0x01, 6, 7, 0b111u, 31, 0x3Bu), // REMUW x31, 0x80000000, 5 -> 3
    };

    for (std::size_t i = 0; i < std::size(prog); ++i) {
        mem.write_raw_u32(kRamBase + i * 4, prog[i]);
    }
    for (std::size_t i = 0; i < std::size(prog); ++i) {
        check(cpu.step(mem).retired(), "M-extension instruction retires");
    }

    check(cpu.read_register(8) == static_cast<std::uint64_t>(-85LL), "MUL");
    check(cpu.read_register(9) == 0x4000000000000000ULL, "MULH INT64_MIN * INT64_MIN");
    check(cpu.read_register(10) == 0ULL, "MULH INT64_MIN * -1");
    check(cpu.read_register(11) == 0ULL, "MULH -1 * -1");
    check(cpu.read_register(12) == kAllOnes, "MULHSU -1 * 2");
    check(cpu.read_register(13) == kInt64Min, "MULHSU INT64_MIN * ~0");
    check(cpu.read_register(14) == 0xFFFFFFFFFFFFFFFEULL, "MULHU ~0 * ~0");
    check(cpu.read_register(15) == static_cast<std::uint64_t>(-3LL), "DIV -17 / 5");
    check(cpu.read_register(16) == static_cast<std::uint64_t>(-2LL), "REM -17 % 5");
    check(cpu.read_register(17) == kAllOnes, "DIV by zero -> -1");
    check(cpu.read_register(18) == kAllOnes, "DIVU by zero -> ~0");
    check(cpu.read_register(19) == static_cast<std::uint64_t>(-17LL), "REM by zero -> dividend");
    check(cpu.read_register(20) == static_cast<std::uint64_t>(-17LL), "REMU by zero -> dividend");
    check(cpu.read_register(21) == kInt64Min, "DIV INT64_MIN / -1 overflow");
    check(cpu.read_register(22) == 0ULL, "REM INT64_MIN % -1 overflow");
    check(cpu.read_register(23) == 0x7FFFFFFFFFFFFFFFULL, "DIVU ~0 / 2");
    check(cpu.read_register(24) == 1ULL, "REMU ~0 % 2");
    check(cpu.read_register(25) == 0ULL, "MULW 32-bit wrap");
    check(cpu.read_register(26) == 0xFFFFFFFF80000000ULL, "DIVW INT32_MIN / -1");
    check(cpu.read_register(27) == 0ULL, "REMW INT32_MIN % -1");
    check(cpu.read_register(28) == kAllOnes, "DIVUW by zero -> ~0");
    check(cpu.read_register(29) == 0xFFFFFFFF80000000ULL, "REMUW by zero sign-extends low 32");
    check(cpu.read_register(30) == 0x0000000040000000ULL, "DIVUW ignores upper 32 bits");
    check(cpu.read_register(31) == 3ULL, "REMUW 0x80000000 % 5 == 3");
}

void test_a_extension() {
    const auto encode_amo = [](std::uint32_t funct5,
                               std::uint32_t rs2,
                               std::uint32_t rs1,
                               std::uint32_t funct3,
                               std::uint32_t rd) {
        return encode_r(funct5 << 2, rs2, rs1, funct3, rd, 0x2Fu);
    };

    // Note: FlatMemory has strict_alignment=false; A extension must STILL enforce alignment!
    FlatMemory mem(kRamBase, 512, /*strict_alignment=*/false);
    Hart cpu;
    cpu.reset(kRamBase);

    const std::uint64_t addr_w = kRamBase + 0x100;
    const std::uint64_t addr_d = kRamBase + 0x120;
    const std::uint64_t addr_d2 = kRamBase + 0x128;

    mem.write_raw_u32(addr_w, 0x80000005u); // negative as int32
    check(mem.write_u64(addr_d, 0x8000000000000005ULL) == MemoryError::None, "setup addr_d");
    check(mem.write_u64(addr_d2, 0x1111222233334444ULL) == MemoryError::None, "setup addr_d2");

    cpu.write_register(1, addr_w);
    cpu.write_register(2, addr_d);
    cpu.write_register(3, addr_d2);
    cpu.write_register(4, 0x0000000AULL);
    cpu.write_register(5, 0xFFFFFFFFFFFFFFFBULL); // -5
    cpu.write_register(6, 0x00000003ULL);

    const std::uint32_t prog[] = {
        // 1. LR.W + SC.W success + second SC.W failure
        encode_amo(0b00010, 0, 1, 0b010, 10), // LR.W x10, (x1) -> sign-ext 0x80000005
        encode_amo(0b00011, 4, 1, 0b010, 11), // SC.W x11, x4, (x1) -> 0 (success), mem = 0xA
        encode_amo(0b00011, 6, 1, 0b010, 12), // SC.W x12, x6, (x1) -> 1 (fail), mem stays 0xA

        // 2. LR.D + SC.D wrong address fails, then LR.D + SC.D matching address succeeds
        encode_amo(0b00010, 0, 2, 0b011, 13), // LR.D x13, (x2) -> 0x8000000000000005
        encode_amo(0b00011, 4, 3, 0b011, 14), // SC.D x14, x4, (x3) -> 1 (wrong addr), addr_d2 untouched
        encode_amo(0b00010, 0, 2, 0b011, 15), // LR.D x15, (x2)
        encode_amo(0b00011, 5, 2, 0b011, 16), // SC.D x16, x5, (x2) -> 0 (success), addr_d = -5

        // 3. All 9 AMO*.W ops on addr_w (currently 0xA = 10)
        encode_amo(0b00000, 6, 1, 0b010, 17), // AMOADD.W -> old 10, new 13
        encode_amo(0b00100, 4, 1, 0b010, 18), // AMOXOR.W -> old 13, new 13^10 = 7
        encode_amo(0b01100, 6, 1, 0b010, 19), // AMOAND.W -> old 7, new 7&3 = 3
        encode_amo(0b01000, 4, 1, 0b010, 20), // AMOOR.W  -> old 3, new 3|10 = 11
        encode_amo(0b00001, 5, 1, 0b010, 21), // AMOSWAP.W -> old 11, new -5 (0xFFFFFFFB)
        encode_amo(0b10000, 6, 1, 0b010, 22), // AMOMIN.W -> old -5, min(-5, 3) = -5
        encode_amo(0b10100, 6, 1, 0b010, 23), // AMOMAX.W -> old -5, max(-5, 3) = 3
        encode_amo(0b11000, 5, 1, 0b010, 24), // AMOMINU.W -> old 3, minu(3, 0xFFFFFFFB) = 3
        encode_amo(0b11100, 5, 1, 0b010, 25), // AMOMAXU.W -> old 3, maxu(3, 0xFFFFFFFB) = 0xFFFFFFFB

        // 4. All 9 AMO*.D ops on addr_d (currently -5)
        encode_amo(0b00000, 4, 2, 0b011, 26), // AMOADD.D -> old -5, new +5
        encode_amo(0b00100, 6, 2, 0b011, 27), // AMOXOR.D -> old 5, new 6
        encode_amo(0b01100, 4, 2, 0b011, 28), // AMOAND.D -> old 6, new 2
        encode_amo(0b01000, 6, 2, 0b011, 29), // AMOOR.D  -> old 2, new 3
        encode_amo(0b00001, 5, 2, 0b011, 30), // AMOSWAP.D -> old 3, new -5
        encode_amo(0b10000, 6, 2, 0b011, 31), // AMOMIN.D -> old -5, new -5
        encode_amo(0b10100, 6, 2, 0b011, 0),  // AMOMAX.D -> new 3
        encode_amo(0b11000, 5, 2, 0b011, 0),  // AMOMINU.D -> new 3
        encode_amo(0b11100, 5, 2, 0b011, 0),  // AMOMAXU.D -> new -5
    };

    for (std::size_t i = 0; i < std::size(prog); ++i) {
        mem.write_raw_u32(kRamBase + i * 4, prog[i]);
    }
    for (std::size_t i = 0; i < std::size(prog); ++i) {
        check(cpu.step(mem).retired(), "A-extension instruction retires");
    }

    check(cpu.read_register(10) == 0xFFFFFFFF80000005ULL, "LR.W sign-extends word");
    check(cpu.read_register(11) == 0ULL, "SC.W succeeds with valid reservation");
    check(cpu.read_register(12) == 1ULL, "Second SC.W fails after reservation consumed");
    check(cpu.read_register(13) == 0x8000000000000005ULL, "LR.D reads 64-bit");
    check(cpu.read_register(14) == 1ULL, "SC.D to wrong address fails");
    check(mem.read_u64(addr_d2, AccessType::Load).value == 0x1111222233334444ULL,
          "Failed SC.D does not write memory");
    check(cpu.read_register(16) == 0ULL, "SC.D succeeds on matching address");

    check(cpu.read_register(17) == 10ULL, "AMOADD.W old value");
    check(cpu.read_register(18) == 13ULL, "AMOXOR.W old value");
    check(cpu.read_register(19) == 7ULL, "AMOAND.W old value");
    check(cpu.read_register(20) == 3ULL, "AMOOR.W old value");
    check(cpu.read_register(21) == 11ULL, "AMOSWAP.W old value");
    check(cpu.read_register(22) == 0xFFFFFFFFFFFFFFFBULL, "AMOMIN.W sign-extends negative old value");
    check(cpu.read_register(23) == 0xFFFFFFFFFFFFFFFBULL, "AMOMAX.W old value");
    check(cpu.read_register(24) == 3ULL, "AMOMINU.W old value");
    check(cpu.read_register(25) == 3ULL, "AMOMAXU.W old value");
    check(mem.read_u32(addr_w, AccessType::Load).value == 0xFFFFFFFBu, "AMO*.W final memory value");

    check(cpu.read_register(26) == 0xFFFFFFFFFFFFFFFBULL, "AMOADD.D old value");
    check(cpu.read_register(27) == 5ULL, "AMOXOR.D old value");
    check(cpu.read_register(28) == 6ULL, "AMOAND.D old value");
    check(cpu.read_register(29) == 2ULL, "AMOOR.D old value");
    check(cpu.read_register(30) == 3ULL, "AMOSWAP.D old value");
    check(cpu.read_register(31) == 0xFFFFFFFFFFFFFFFBULL, "AMOMIN.D old value");
    check(mem.read_u64(addr_d, AccessType::Load).value == 0xFFFFFFFFFFFFFFFBULL,
          "AMO*.D final memory value");

    // Atomic alignment and fault classification checks
    const std::uint64_t fault_pc = kRamBase + 0x180;
    mem.write_raw_u32(fault_pc + 0x00, encode_amo(0b00010, 0, 7, 0b010, 8)); // LR.W
    mem.write_raw_u32(fault_pc + 0x04, encode_amo(0b00011, 4, 7, 0b010, 8)); // SC.W
    mem.write_raw_u32(fault_pc + 0x08, encode_amo(0b00010, 0, 7, 0b011, 8)); // LR.D
    mem.write_raw_u32(fault_pc + 0x0C, encode_amo(0b00000, 4, 7, 0b011, 8)); // AMOADD.D
    mem.write_raw_u32(fault_pc + 0x10, encode_amo(0b00000, 4, 7, 0b010, 8)); // AMOADD.W

    cpu.write_register(7, addr_w + 2); // 2-byte aligned (misaligned for .W)
    cpu.set_pc(fault_pc + 0x00);
    const auto lr_mis = cpu.step(mem);
    check(lr_mis.status == StepStatus::Trap && lr_mis.trap &&
          lr_mis.trap->cause == ExceptionCode::LoadAddressMisaligned &&
          lr_mis.trap->tval == addr_w + 2,
          "Misaligned LR.W raises LoadAddressMisaligned");

    cpu.set_pc(fault_pc + 0x04);
    const auto sc_mis = cpu.step(mem);
    check(sc_mis.status == StepStatus::Trap && sc_mis.trap &&
          sc_mis.trap->cause == ExceptionCode::StoreAmoAddressMisaligned &&
          sc_mis.trap->tval == addr_w + 2,
          "Misaligned SC.W raises StoreAmoAddressMisaligned");

    cpu.write_register(7, addr_d + 4); // 4-byte aligned (misaligned for .D)
    cpu.set_pc(fault_pc + 0x08);
    const auto lrd_mis = cpu.step(mem);
    check(lrd_mis.status == StepStatus::Trap && lrd_mis.trap &&
          lrd_mis.trap->cause == ExceptionCode::LoadAddressMisaligned &&
          lrd_mis.trap->tval == addr_d + 4,
          "Misaligned LR.D raises LoadAddressMisaligned");

    cpu.set_pc(fault_pc + 0x0C);
    const auto amod_mis = cpu.step(mem);
    check(amod_mis.status == StepStatus::Trap && amod_mis.trap &&
          amod_mis.trap->cause == ExceptionCode::StoreAmoAddressMisaligned &&
          amod_mis.trap->tval == addr_d + 4,
          "Misaligned AMOADD.D raises StoreAmoAddressMisaligned");

    cpu.write_register(7, 0x1000ULL); // out-of-bounds aligned address
    cpu.set_pc(fault_pc + 0x10);
    const auto amo_oob = cpu.step(mem);
    check(amo_oob.status == StepStatus::Trap && amo_oob.trap &&
          amo_oob.trap->cause == ExceptionCode::StoreAmoAccessFault &&
          amo_oob.trap->tval == 0x1000ULL,
          "Out-of-bounds AMOADD.W raises StoreAmoAccessFault");
}

void test_sum_loop_program() {
    // Guest program: sum = 0; for (i = 1; i <= 10; ++i) sum += i; *(uint64_t*)(base + 0x80) = sum; ecall;
    // x1 = i, x2 = limit (10), x3 = sum, x4 = output address
    FlatMemory mem(kRamBase, 256);
    Hart cpu;
    cpu.reset(kRamBase);

    const std::uint32_t prog[] = {
        encode_i(1, 0, 0b000u, 1, 0x13u),       // 0x00: ADDI x1, x0, 1
        encode_i(10, 0, 0b000u, 2, 0x13u),      // 0x04: ADDI x2, x0, 10
        encode_i(0, 0, 0b000u, 3, 0x13u),       // 0x08: ADDI x3, x0, 0
        encode_r(0x00, 1, 3, 0b000u, 3, 0x33u), // 0x0C: ADD x3, x3, x1
        encode_i(1, 1, 0b000u, 1, 0x13u),       // 0x10: ADDI x1, x1, 1
        encode_b(-8, 1, 2, 0b101u, 0x63u),      // 0x14: BGE x2, x1, -8 (loop while 10 >= i -> 0x0C)
        encode_u(0x00000000u, 4, 0x17u),        // 0x18: AUIPC x4, 0 -> 0x80000018
        encode_s(0x68, 3, 4, 0b011u, 0x23u),    // 0x1C: SD x3, 0x68(x4) -> store to 0x80000080
        0x00000073u,                            // 0x20: ECALL
    };

    for (std::size_t i = 0; i < std::size(prog); ++i) {
        mem.write_raw_u32(kRamBase + i * 4, prog[i]);
    }

    int steps = 0;
    constexpr int kMaxSteps = 100;
    StepStatus last_status = StepStatus::Retired;
    ExceptionCode last_cause = ExceptionCode::IllegalInstruction;

    while (steps < kMaxSteps) {
        const auto r = cpu.step(mem);
        ++steps;
        last_status = r.status;
        if (!r.retired()) {
            if (r.trap) {
                last_cause = r.trap->cause;
            }
            break;
        }
    }

    check(last_status == StepStatus::Trap &&
          last_cause == ExceptionCode::EnvironmentCallFromMMode,
          "Loop program terminates cleanly on ECALL");
    check(steps == 36, "Exact step count (3 init + 10*3 loop + 2 store + 1 ecall = 36)");
    check(cpu.read_register(3) == 55ULL, "Sum 1..10 == 55 in x3");
    check(mem.read_u64(kRamBase + 0x80, AccessType::Load).value == 55ULL,
          "Sum 1..10 == 55 stored to guest memory");
}

} // namespace

int main() {
    test_alu_and_upper_imm();
    test_rv64_word_ops();
    test_loads_and_stores();
    test_branches_and_jumps();
    test_rvc_mixed_and_two_stage_fetch();
    test_traps_faults_and_fences();
    test_m_extension();
    test_a_extension();
    test_sum_loop_program();

    if (g_failures != 0) {
        std::cerr << "[FAIL] cpu_execute_test finished with " << g_failures << " failure(s)\n";
        return 1;
    }

    std::cout << "[PASS] CPU execute tests\n";
    return 0;
}

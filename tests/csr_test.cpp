#include "wuwacp/cpu/csr.hpp"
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
using wuwacp::CsrFile;
using wuwacp::ExceptionCode;
using wuwacp::Hart;
using wuwacp::MemoryError;
using wuwacp::MemoryInterface;
using wuwacp::MemoryResult;
using wuwacp::StepStatus;

class SimpleMemory final : public MemoryInterface {
public:
    SimpleMemory(std::uint64_t base, std::size_t size)
        : base_(base), data_(size, 0) {}

    void write_inst(std::uint64_t addr, std::uint32_t inst) {
        check(write_u32(addr, inst) == MemoryError::None, "SimpleMemory::write_inst");
    }

    MemoryResult<std::uint8_t> read_u8(std::uint64_t a, AccessType) override {
        return read_le<std::uint8_t>(a, 1);
    }
    MemoryResult<std::uint16_t> read_u16(std::uint64_t a, AccessType) override {
        return read_le<std::uint16_t>(a, 2);
    }
    MemoryResult<std::uint32_t> read_u32(std::uint64_t a, AccessType) override {
        return read_le<std::uint32_t>(a, 4);
    }
    MemoryResult<std::uint64_t> read_u64(std::uint64_t a, AccessType) override {
        return read_le<std::uint64_t>(a, 8);
    }
    MemoryError write_u8(std::uint64_t a, std::uint8_t v) override {
        return write_le<std::uint8_t>(a, 1, v);
    }
    MemoryError write_u16(std::uint64_t a, std::uint16_t v) override {
        return write_le<std::uint16_t>(a, 2, v);
    }
    MemoryError write_u32(std::uint64_t a, std::uint32_t v) override {
        return write_le<std::uint32_t>(a, 4, v);
    }
    MemoryError write_u64(std::uint64_t a, std::uint64_t v) override {
        return write_le<std::uint64_t>(a, 8, v);
    }

private:
    template <typename T>
    MemoryResult<T> read_le(std::uint64_t addr, std::size_t width) const noexcept {
        if (addr < base_) {
            return MemoryResult<T>::failure(MemoryError::AccessFault);
        }
        const std::uint64_t off = addr - base_;
        if (off > data_.size() || width > data_.size() - off) {
            return MemoryResult<T>::failure(MemoryError::AccessFault);
        }
        T val = 0;
        for (std::size_t i = 0; i < width; ++i) {
            val |= static_cast<T>(static_cast<std::uint64_t>(data_[off + i]) << (i * 8u));
        }
        return MemoryResult<T>::success(val);
    }

    template <typename T>
    MemoryError write_le(std::uint64_t addr, std::size_t width, T val) noexcept {
        if (addr < base_) {
            return MemoryError::AccessFault;
        }
        const std::uint64_t off = addr - base_;
        if (off > data_.size() || width > data_.size() - off) {
            return MemoryError::AccessFault;
        }
        for (std::size_t i = 0; i < width; ++i) {
            data_[off + i] = static_cast<std::uint8_t>((val >> (i * 8u)) & 0xFFu);
        }
        return MemoryError::None;
    }

    std::uint64_t base_;
    std::vector<std::uint8_t> data_;
};

constexpr std::uint32_t encode_csr(
    std::uint16_t csr,
    std::uint32_t rs1_or_uimm,
    std::uint32_t funct3,
    std::uint32_t rd
) noexcept {
    return (static_cast<std::uint32_t>(csr) << 20) |
           ((rs1_or_uimm & 0x1Fu) << 15) |
           ((funct3 & 0x7u) << 12) |
           ((rd & 0x1Fu) << 7) |
           0x73u;
}

void test_csr_file_direct() {
    CsrFile csrs;
    csrs.reset();

    check(csrs.read(wuwacp::csr_addr::kMisa) == wuwacp::kMisaRv64Imac, "misa reports RV64IMAC");
    check(csrs.read(wuwacp::csr_addr::kMhartid) == 0ULL, "mhartid == 0");
    check(csrs.read(wuwacp::csr_addr::kMscratch) == 0ULL, "mscratch resets to 0");
    check(!csrs.read(0x999u).has_value(), "unknown CSR read returns nullopt");

    check(csrs.write(wuwacp::csr_addr::kMscratch, 0x123456789ABCDEF0ULL), "mscratch write succeeds");
    check(csrs.read(wuwacp::csr_addr::kMscratch) == 0x123456789ABCDEF0ULL, "mscratch readback");

    check(csrs.write(wuwacp::csr_addr::kMisa, 0ULL), "misa WARL write does not trap");
    check(csrs.read(wuwacp::csr_addr::kMisa) == wuwacp::kMisaRv64Imac, "misa remains RV64IMAC");

    check(!csrs.write(wuwacp::csr_addr::kMhartid, 1ULL), "read-only mhartid rejects write");
    check(!csrs.write(0x999u, 1ULL), "unknown CSR rejects write");
}

void test_zicsr_instructions() {
    constexpr std::uint64_t kBase = 0x80000000ULL;
    SimpleMemory mem(kBase, 256);
    Hart cpu;
    cpu.reset(kBase);

    using namespace wuwacp::csr_addr;

    cpu.write_register(1, 0x00F0ULL);
    cpu.write_register(2, 0x000FULL);
    cpu.write_register(3, 0x0033ULL);
    cpu.write_register(4, 0ULL); // value is 0, but rs1 index is non-zero!

    const std::uint32_t prog[] = {
        // CSRRW x10, mscratch, x1 -> x10 = 0, mscratch = 0xF0
        encode_csr(kMscratch, 1, 0b001u, 10),
        // CSRRS x11, mscratch, x2 -> x11 = 0xF0, mscratch = 0xFF
        encode_csr(kMscratch, 2, 0b010u, 11),
        // CSRRC x12, mscratch, x3 -> x12 = 0xFF, mscratch = 0xCC
        encode_csr(kMscratch, 3, 0b011u, 12),
        // CSRRWI x13, mscratch, 0x15 -> x13 = 0xCC, mscratch = 0x15
        encode_csr(kMscratch, 0x15u, 0b101u, 13),
        // CSRRSI x14, mscratch, 0x0A -> x14 = 0x15, mscratch = 0x1F
        encode_csr(kMscratch, 0x0Au, 0b110u, 14),
        // CSRRCI x15, mscratch, 0x05 -> x15 = 0x1F, mscratch = 0x1A
        encode_csr(kMscratch, 0x05u, 0b111u, 15),
        // Read-only CSR (mhartid) via CSRRS with rs1=x0 (no write!) -> MUST succeed
        encode_csr(kMhartid, 0, 0b010u, 16),
        // Read-only CSR (mhartid) via CSRRSI with uimm=0 (no write!) -> MUST succeed
        encode_csr(kMhartid, 0, 0b110u, 17),
        // Read minstret before & after to verify retirement counting
        encode_csr(kMinstret, 0, 0b010u, 18),
        encode_csr(kMinstret, 0, 0b010u, 19),
        // Direct write to minstret = 0x1F via CSRRWI -> must stay 0x1F after retirement
        encode_csr(kMinstret, 0x1Fu, 0b101u, 0),
        encode_csr(kMinstret, 0, 0b010u, 20),
    };

    for (std::size_t i = 0; i < std::size(prog); ++i) {
        mem.write_inst(kBase + i * 4, prog[i]);
    }
    for (std::size_t i = 0; i < std::size(prog); ++i) {
        check(cpu.step(mem).retired(), "Valid Zicsr instruction retires");
    }

    check(cpu.read_register(10) == 0ULL, "CSRRW old mscratch");
    check(cpu.read_register(11) == 0xF0ULL, "CSRRS old mscratch");
    check(cpu.read_register(12) == 0xFFULL, "CSRRC old mscratch");
    check(cpu.read_register(13) == 0xCCULL, "CSRRWI old mscratch");
    check(cpu.read_register(14) == 0x15ULL, "CSRRSI old mscratch");
    check(cpu.read_register(15) == 0x1FULL, "CSRRCI old mscratch");
    check(cpu.csrs().read(kMscratch) == 0x1AULL, "final mscratch");
    check(cpu.read_register(16) == 0ULL, "CSRRS rs1=x0 reads read-only mhartid");
    check(cpu.read_register(17) == 0ULL, "CSRRSI uimm=0 reads read-only mhartid");
    check(cpu.read_register(18) == 8ULL, "minstret counts previous 8 retired instructions");
    check(cpu.read_register(19) == 9ULL, "minstret increments by 1");
    check(cpu.read_register(20) == 0x1FULL, "explicit write to minstret is not double-incremented");

    // Trap cases: writing read-only CSR or accessing unknown CSR must trap
    // and leave rd and PC unmodified!
    const std::uint64_t trap_base = kBase + 0x80;
    // 1. CSRRS x21, mhartid, x4 (rs1 != x0 even though x4 == 0 -> write attempted -> trap!)
    mem.write_inst(trap_base + 0x00, encode_csr(kMhartid, 4, 0b010u, 21));
    // 2. CSRRSI x21, mhartid, 1 (uimm != 0 -> write attempted -> trap!)
    mem.write_inst(trap_base + 0x04, encode_csr(kMhartid, 1, 0b110u, 21));
    // 3. CSRRW x0, mhartid, x0 (CSRRW always writes even if rd=x0, rs1=x0 -> trap!)
    mem.write_inst(trap_base + 0x08, encode_csr(kMhartid, 0, 0b001u, 0));
    // 4. CSRRS x21, 0x999, x0 (unknown CSR -> trap!)
    mem.write_inst(trap_base + 0x0C, encode_csr(0x999u, 0, 0b010u, 21));

    cpu.write_register(21, 0xDEADBEEFULL);
    for (std::uint64_t off = 0; off <= 0x0C; off += 4) {
        cpu.set_pc(trap_base + off);
        const auto r = cpu.step(mem);
        check(r.status == StepStatus::Trap && r.trap &&
              r.trap->cause == ExceptionCode::IllegalInstruction &&
              cpu.pc() == trap_base + off &&
              cpu.read_register(21) == 0xDEADBEEFULL,
              "Invalid CSR access traps without mutating rd or PC");
    }
}

} // namespace

int main() {
    test_csr_file_direct();
    test_zicsr_instructions();

    if (g_failures != 0) {
        std::cerr << "[FAIL] csr_test finished with " << g_failures << " failure(s)\n";
        return 1;
    }

    std::cout << "[PASS] CSR / Zicsr tests\n";
    return 0;
}

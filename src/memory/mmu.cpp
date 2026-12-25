#include "wuwacp/memory/mmu.hpp"
namespace wuwacp {
MemoryResult<std::uint64_t> Mmu::translate(std::uint64_t va, AccessType type, unsigned width) {
    using Result = MemoryResult<std::uint64_t>;
    constexpr auto page = Result::failure(MemoryError::PageFault);
    constexpr auto access = Result::failure(MemoryError::AccessFault);
    constexpr unsigned V = 1, R = 2, W = 4, X = 8, U = 16, A = 64, D = 128;
    constexpr auto ppn_mask = (1ULL << 44) - 1;
    if (!width || va % width)
        return Result::failure(MemoryError::Misaligned);
    const auto s = c_.reg[csr_addr::kMstatus], satp = c_.reg[csr_addr::kSatp];
    auto mode = c_.mode;
    const bool fetch = type == AccessType::Fetch, store = type == AccessType::Store;
    if (!fetch && mode == Mode::Machine && (s & status::mprv))
        mode = static_cast<Mode>((s & status::mpp) >> 11);
    if (mode == Mode::Machine || !(satp >> 60))
        return c_.pmp.permits(va, width, type, mode == Mode::Machine) ? Result::success(va) : access;
    if ((va >> 38) != 0 && (va >> 38) != ((1ULL << 26) - 1))
        return page;
    auto table = (satp & ppn_mask) << 12;
    for (int level = 2; level >= 0; --level) {
        const auto shift = 12 + level * 9;
        const auto slot = table + 8 * ((va >> shift) & 511);
        if (!c_.pmp.permits(slot, 8, AccessType::Load, false))
            return access;
        const auto read = bus_.read_u64(slot, AccessType::Load);
        if (!read.ok())
            return access;
        const auto pte = read.value;
        if (!(pte & V) || (!(pte & R) && (pte & W)) || (pte >> 54))
            return page;
        table = ((pte >> 10) & ppn_mask) << 12;
        if (!(pte & (R | X))) {
            if (pte & (A | D | U))
                return page;
            continue;
        }
        const auto mask = (1ULL << shift) - 1;
        if (table & mask)
            return page;
        if (mode == Mode::User && !(pte & U))
            return page;
        if (mode == Mode::Supervisor && (pte & U) && (fetch || !(s & status::sum)))
            return page;
        const auto required = fetch ? X : store ? W : ((s & status::mxr) ? R | X : R);
        if (!(pte & required))
            return page;
        // Single hart, synchronous bus: no interleaving during the PTE update.
        const auto updated = pte | A | (store ? D : 0);
        if (updated != pte && (!c_.pmp.permits(slot, 8, AccessType::Store, false) ||
                               bus_.write_u64(slot, updated) != MemoryError::None))
            return access;
        const auto pa = table | (va & mask);
        return c_.pmp.permits(pa, width, type, false) ? Result::success(pa) : access;
    }
    return page;
}
MemoryResult<std::uint8_t> Mmu::read_u8(std::uint64_t va, AccessType type) {
    auto pa = translate(va, type, sizeof(std::uint8_t));
    if (!pa.ok())
        return MemoryResult<std::uint8_t>::failure(pa.error);
    return bus_.read_u8(pa.value, type);
}
MemoryError Mmu::write_u8(std::uint64_t va, std::uint8_t value) {
    auto pa = translate(va, AccessType::Store, sizeof(std::uint8_t));
    if (!pa.ok())
        return pa.error;
    return bus_.write_u8(pa.value, value);
}
MemoryResult<std::uint16_t> Mmu::read_u16(std::uint64_t va, AccessType type) {
    auto pa = translate(va, type, sizeof(std::uint16_t));
    if (!pa.ok())
        return MemoryResult<std::uint16_t>::failure(pa.error);
    return bus_.read_u16(pa.value, type);
}
MemoryError Mmu::write_u16(std::uint64_t va, std::uint16_t value) {
    auto pa = translate(va, AccessType::Store, sizeof(std::uint16_t));
    if (!pa.ok())
        return pa.error;
    return bus_.write_u16(pa.value, value);
}
MemoryResult<std::uint32_t> Mmu::read_u32(std::uint64_t va, AccessType type) {
    auto pa = translate(va, type, sizeof(std::uint32_t));
    if (!pa.ok())
        return MemoryResult<std::uint32_t>::failure(pa.error);
    return bus_.read_u32(pa.value, type);
}
MemoryError Mmu::write_u32(std::uint64_t va, std::uint32_t value) {
    auto pa = translate(va, AccessType::Store, sizeof(std::uint32_t));
    if (!pa.ok())
        return pa.error;
    return bus_.write_u32(pa.value, value);
}
MemoryResult<std::uint64_t> Mmu::read_u64(std::uint64_t va, AccessType type) {
    auto pa = translate(va, type, sizeof(std::uint64_t));
    if (!pa.ok())
        return MemoryResult<std::uint64_t>::failure(pa.error);
    return bus_.read_u64(pa.value, type);
}
MemoryError Mmu::write_u64(std::uint64_t va, std::uint64_t value) {
    auto pa = translate(va, AccessType::Store, sizeof(std::uint64_t));
    if (!pa.ok())
        return pa.error;
    return bus_.write_u64(pa.value, value);
}
} // namespace wuwacp

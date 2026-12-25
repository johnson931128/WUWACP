#include "wuwacp/cpu/pmp.hpp"
#include <bit>
namespace wuwacp {
namespace {
constexpr unsigned cfg = 0x3a0, addr = 0x3b0, lock = 128, mode = 24, tor = 8, napot = 24;
}
bool Pmp::implements(unsigned csr) const {
    return enabled && (csr == cfg || csr == cfg + 2 || (csr >= addr && csr < addr + 16));
}
std::uint64_t Pmp::read(unsigned csr) const {
    if (!implements(csr))
        return 0;
    if (csr >= addr)
        return address_[csr - addr];
    std::uint64_t result = 0;
    for (unsigned i = 0; i < 8; i++)
        result |= std::uint64_t{config_[(csr - cfg) * 4 + i]} << (8 * i);
    return result;
}
void Pmp::write(unsigned csr, std::uint64_t value) {
    if (!implements(csr))
        return;
    if (csr >= addr) {
        const auto i = csr - addr;
        if ((config_[i] & lock) || (i < 15 && (config_[i + 1] & (lock | mode)) == (lock | tor)))
            return;
        address_[i] = value & ((1ULL << 54) - 1);
        return;
    }
    for (unsigned i = 0; i < 8; i++) {
        auto &c = config_[(csr - cfg) * 4 + i];
        if (c & lock)
            continue;
        c = (value >> (8 * i)) & 0x9f;
        if ((c & 3) == 2)
            c &= 0xfd;
    }
}
bool Pmp::permits(std::uint64_t a, unsigned width, AccessType type, bool machine) const {
    if (!enabled)
        return true;
    if (!width || a >= (1ULL << 56) || width > (1ULL << 56) - a)
        return false;
    const unsigned permission = type == AccessType::Fetch ? 4 : type == AccessType::Load ? 1 : 2;
    for (unsigned i = 0; i < 16; ++i) {
        const auto c = config_[i];
        if (!(c & mode))
            continue;
        auto lo = address_[i] << 2, hi = lo + 4;
        if ((c & mode) == tor) {
            hi = lo;
            lo = i ? address_[i - 1] << 2 : 0;
        }
        if ((c & mode) == napot) {
            const auto size = 1ULL << (3 + std::countr_one(address_[i]));
            lo &= ~(size - 1);
            hi = lo + size;
        }
        if (lo >= hi || a >= hi || a + width <= lo)
            continue;
        return a >= lo && a + width <= hi && ((machine && !(c & lock)) || (c & permission));
    }
    return machine;
}
} // namespace wuwacp

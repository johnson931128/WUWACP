#include "wuwacp/devices/plic.hpp"
#include <bit>
namespace wuwacp {
namespace {
constexpr unsigned pending = 0x1000, enable = 0x2000, threshold = 0x200000, claim = threshold + 4;
}
void Plic::line(unsigned id, bool level) {
    if (!id || id >= 32)
        return;
    const auto bit = 1u << id;
    if (level) {
        level_ |= bit;
        pending_ |= bit & ~claimed_;
    } else
        level_ &= ~bit;
}
unsigned Plic::select() const {
    unsigned best = 0;
    for (auto bits = pending_ & enabled_; bits; bits &= bits - 1) {
        const auto id = std::countr_zero(bits);
        if (priority_[id] > priority_[best])
            best = id;
    }
    return best;
}
bool Plic::asserted() const { return priority_[select()] > threshold_; }
std::uint32_t Plic::read(std::uint32_t a) {
    if (a < 128)
        return priority_[a / 4];
    if (a == pending)
        return pending_;
    if (a == enable)
        return enabled_;
    if (a == threshold)
        return threshold_;
    if (a == claim) {
        auto id = select();
        if (id) {
            pending_ &= ~(1u << id);
            claimed_ |= 1u << id;
        }
        return id;
    }
    return 0;
}
void Plic::write(std::uint32_t a, std::uint32_t v) {
    if (a >= 4 && a < 128)
        priority_[a / 4] = v & 7;
    if (a == enable)
        enabled_ = v & ~1u;
    if (a == threshold)
        threshold_ = v & 7;
    if (a == claim && v && v < 32) {
        const auto bit = (1u << v) & enabled_ & claimed_;
        claimed_ &= ~bit;
        pending_ |= bit & level_;
    }
}
} // namespace wuwacp

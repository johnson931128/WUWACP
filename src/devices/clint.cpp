#include "wuwacp/devices/clint.hpp"
namespace wuwacp {
namespace {
constexpr unsigned mtimecmp = 0x4000, mtime = 0xbff8, msip = 8, mtip = 128;
}
void Clint::tick(CsrFile &c) {
    c.time = ++time;
    auto &mip = c.reg[csr_addr::kMip];
    mip = (mip & ~std::uint64_t(msip | mtip)) | (time >= compare ? mtip : 0) | (software ? msip : 0);
}
std::uint32_t Clint::read(std::uint32_t a) {
    if (a == 0)
        return software;
    if ((a & ~4u) != mtime && (a & ~4u) != mtimecmp)
        return 0;
    return static_cast<std::uint32_t>(((a & ~4u) == mtime ? time : compare) >> (a % 8 * 8));
}
void Clint::write(std::uint32_t a, std::uint32_t v) {
    if (a == 0)
        software = v & 1;
    if ((a & ~4u) != mtime && (a & ~4u) != mtimecmp)
        return;
    auto &r = (a & ~4u) == mtime ? time : compare;
    auto shift = a % 8 * 8;
    r = (r & ~(0xffffffffULL << shift)) | (std::uint64_t{v} << shift);
}
MemoryResult<std::uint64_t> Clint::read_u64(std::uint64_t a, AccessType t) {
    using R = MemoryResult<std::uint64_t>;
    if (t != AccessType::Load || (a != mtime && a != mtimecmp))
        return R::failure(MemoryError::AccessFault);
    return R::success(a == mtime ? time : compare);
}
MemoryError Clint::write_u64(std::uint64_t a, std::uint64_t v) {
    if (a != mtime && a != mtimecmp)
        return MemoryError::AccessFault;
    (a == mtime ? time : compare) = v;
    return MemoryError::None;
}
} // namespace wuwacp

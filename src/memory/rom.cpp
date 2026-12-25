#include "wuwacp/memory/rom.hpp"
#include <utility>
namespace wuwacp {
Rom::Rom(std::vector<std::uint8_t> bytes) : bytes_(std::move(bytes)) {}
Rom Rom::reset_rom(std::uint64_t firmware, std::uint64_t dtb) {
    std::vector<std::uint8_t> image(4096);
    unsigned cursor = 0;
    auto emit = [&](std::uint64_t value, unsigned size = 8) {
        for (unsigned i = 0; i < size; ++i)
            image[cursor++] = static_cast<std::uint8_t>(value >> (8 * i));
    };
    emit(0x00000617, 4); // auipc a2,0
    emit(0x02860613, 4); // addi a2,a2,40
    emit(0xf1402573, 4); // csrr a0,mhartid
    emit(0xff863583, 4); // ld a1,-8(a2)
    emit(0xff063283, 4); // ld t0,-16(a2)
    emit(0x00028067, 4); // jr t0
    emit(firmware);
    emit(dtb);
    // OpenSBI fw_dynamic_info v2: magic, version, next address/mode, options, boot hart.
    emit(0x4942534f);
    emit(2);
    emit(flash_base);
    emit(1);
    emit(0);
    emit(0);
    return Rom(std::move(image));
}
template <class T> MemoryResult<T> Rom::read(std::uint64_t a, AccessType type) const {
    using R = MemoryResult<T>;
    if (type == AccessType::Store || a >= bytes_.size() || sizeof(T) > bytes_.size() - a)
        return R::failure(MemoryError::AccessFault);
    if (a % sizeof(T))
        return R::failure(MemoryError::Misaligned);
    std::uint64_t v = 0;
    for (unsigned i = 0; i < sizeof(T); ++i)
        v |= std::uint64_t{bytes_[a + i]} << (8 * i);
    return R::success(static_cast<T>(v));
}
MemoryResult<std::uint8_t> Rom::read_u8(std::uint64_t a, AccessType t) {
    return read<std::uint8_t>(a, t);
}
MemoryResult<std::uint16_t> Rom::read_u16(std::uint64_t a, AccessType t) {
    return read<std::uint16_t>(a, t);
}
MemoryResult<std::uint32_t> Rom::read_u32(std::uint64_t a, AccessType t) {
    return read<std::uint32_t>(a, t);
}
MemoryResult<std::uint64_t> Rom::read_u64(std::uint64_t a, AccessType t) {
    return read<std::uint64_t>(a, t);
}
} // namespace wuwacp

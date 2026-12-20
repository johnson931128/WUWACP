#include "wuwacp/memory/ram.hpp"
#include <algorithm>
#include <stdexcept>
namespace wuwacp {
void Ram::reset(const std::vector<std::uint8_t> &image) {
    if (image.size() > size_)
        throw std::invalid_argument("Image exceeds RAM");
    bytes_.assign(image.begin(), image.end());
    bytes_.resize(size_);
}
std::span<std::uint8_t> Ram::dma(std::uint64_t offset, std::size_t length) {
    if (offset >= bytes_.size() || length > bytes_.size() - offset)
        return {};
    return {bytes_.data() + offset, length};
}
bool Ram::inspect(std::uint64_t offset, std::span<std::uint8_t> out) const {
    if (offset >= bytes_.size() || out.size() > bytes_.size() - offset)
        return false;
    std::copy_n(bytes_.data() + offset, out.size(), out.begin());
    return true;
}
MemoryError Ram::check(std::uint64_t offset, std::size_t width) const {
    if (offset % width != 0) {
        return MemoryError::Misaligned;
    }
    if (width > bytes_.size() || offset > bytes_.size() - width) {
        return MemoryError::AccessFault;
    }
    return MemoryError::None;
}
template <class T> MemoryResult<T> Ram::read(std::uint64_t offset) const {
    const auto error = check(offset, sizeof(T));
    if (error != MemoryError::None) {
        return MemoryResult<T>::failure(error);
    }
    const auto index = static_cast<std::size_t>(offset);
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        value |= static_cast<std::uint64_t>(bytes_[index + i]) << (8 * i);
    }
    return MemoryResult<T>::success(static_cast<T>(value));
}
template <class T> MemoryError Ram::write(std::uint64_t offset, T value) {
    const auto error = check(offset, sizeof(T));
    if (error != MemoryError::None) {
        return error;
    }
    const auto index = static_cast<std::size_t>(offset);
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        bytes_[index + i] = static_cast<std::uint8_t>(value >> (8 * i));
    }
    return MemoryError::None;
}
MemoryResult<std::uint8_t> Ram::read_u8(std::uint64_t a, AccessType) { return read<std::uint8_t>(a); }
MemoryResult<std::uint16_t> Ram::read_u16(std::uint64_t a, AccessType) { return read<std::uint16_t>(a); }
MemoryResult<std::uint32_t> Ram::read_u32(std::uint64_t a, AccessType) { return read<std::uint32_t>(a); }
MemoryResult<std::uint64_t> Ram::read_u64(std::uint64_t a, AccessType) { return read<std::uint64_t>(a); }
MemoryError Ram::write_u8(std::uint64_t a, std::uint8_t v) { return write(a, v); }
MemoryError Ram::write_u16(std::uint64_t a, std::uint16_t v) { return write(a, v); }
MemoryError Ram::write_u32(std::uint64_t a, std::uint32_t v) { return write(a, v); }
MemoryError Ram::write_u64(std::uint64_t a, std::uint64_t v) { return write(a, v); }
} // namespace wuwacp

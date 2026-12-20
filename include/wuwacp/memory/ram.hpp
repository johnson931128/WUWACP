#pragma once
#include "wuwacp/memory/memory_interface.hpp"
#include <algorithm>
#include <span>
#include <vector>
namespace wuwacp {
class Ram final : public MemoryInterface {
  public:
    explicit Ram(std::size_t size) : size_(size), bytes_(size) {}
    void reset(const std::vector<std::uint8_t> &image) {
        bytes_.assign(image.begin(), image.end());
        bytes_.resize(size_);
    }

    // DMA is restricted to the RAM endpoint. No MMIO or host pointer arithmetic outside it.
    std::span<std::uint8_t> dma(std::uint64_t offset,std::size_t length) {
        if(offset>=bytes_.size()||length>bytes_.size()-offset)return {};
        return {bytes_.data()+offset,length};
    }

    bool inspect(std::uint64_t offset, std::span<std::uint8_t> out) const {
        if (offset >= bytes_.size() || out.size() > bytes_.size() - offset)
            return false;
        std::copy_n(bytes_.data() + offset, out.size(), out.begin());
        return true;
    }

    MemoryResult<std::uint8_t> read_u8(std::uint64_t a, AccessType) override;
    MemoryResult<std::uint16_t> read_u16(std::uint64_t a, AccessType) override;
    MemoryResult<std::uint32_t> read_u32(std::uint64_t a, AccessType) override;
    MemoryResult<std::uint64_t> read_u64(std::uint64_t a, AccessType) override;
    MemoryError write_u8(std::uint64_t a, std::uint8_t v) override;
    MemoryError write_u16(std::uint64_t a, std::uint16_t v) override;
    MemoryError write_u32(std::uint64_t a, std::uint32_t v) override;
    MemoryError write_u64(std::uint64_t a, std::uint64_t v) override;

  private:
    MemoryError check(std::uint64_t offset, std::size_t width) const {
        if (offset % width != 0) {
            return MemoryError::Misaligned;
        }
        if (width > bytes_.size() || offset > bytes_.size() - width) {
            return MemoryError::AccessFault;
        }
        return MemoryError::None;
    }

    template <class T> MemoryResult<T> read(std::uint64_t offset) const {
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

    template <class T> MemoryError write(std::uint64_t offset, T value) {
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

    std::size_t size_;
    std::vector<std::uint8_t> bytes_;
};

} // namespace wuwacp

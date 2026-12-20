#pragma once
#include "wuwacp/memory/memory_interface.hpp"
#include <span>
#include <vector>
namespace wuwacp {
class Ram final : public MemoryInterface {
  public:
    explicit Ram(std::size_t size) : size_(size), bytes_(size) {}
    void reset(const std::vector<std::uint8_t> &image);

    // DMA is restricted to the RAM endpoint. No MMIO or host pointer arithmetic outside it.
    std::span<std::uint8_t> dma(std::uint64_t offset, std::size_t length);

    bool inspect(std::uint64_t offset, std::span<std::uint8_t> out) const;

    MemoryResult<std::uint8_t> read_u8(std::uint64_t a, AccessType) override;
    MemoryResult<std::uint16_t> read_u16(std::uint64_t a, AccessType) override;
    MemoryResult<std::uint32_t> read_u32(std::uint64_t a, AccessType) override;
    MemoryResult<std::uint64_t> read_u64(std::uint64_t a, AccessType) override;
    MemoryError write_u8(std::uint64_t a, std::uint8_t v) override;
    MemoryError write_u16(std::uint64_t a, std::uint16_t v) override;
    MemoryError write_u32(std::uint64_t a, std::uint32_t v) override;
    MemoryError write_u64(std::uint64_t a, std::uint64_t v) override;

  private:
    MemoryError check(std::uint64_t offset, std::size_t width) const;

    template <class T> MemoryResult<T> read(std::uint64_t offset) const;

    template <class T> MemoryError write(std::uint64_t offset, T value);

    std::size_t size_;
    std::vector<std::uint8_t> bytes_;
};

} // namespace wuwacp

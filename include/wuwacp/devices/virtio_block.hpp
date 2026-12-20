#pragma once
#include "wuwacp/devices/mmio.hpp"
#include "wuwacp/memory/ram.hpp"
#include <memory>
#include <cstdio>
#include <string>
namespace wuwacp {
class VirtioBlock final : public Mmio32 {
  public:
    static constexpr unsigned base = 0x10001000, extent = 0x1000;
    VirtioBlock(Ram &ram, const std::string &path);
    void reset();
    bool interrupt() const { return q_.irq != 0; }
    std::uint32_t read(std::uint32_t offset) override;
    void write(std::uint32_t offset, std::uint32_t value) override;

  private:
    using Bytes = std::span<std::uint8_t>;
    Bytes dma(std::uint64_t address, std::size_t size);
    struct Queue {
        unsigned device_sel = 0, driver_sel = 0, low = 0, high = 0, selected = 0, num = 0, ready = 0,
                 irq = 0, status = 0;
        std::uint64_t desc = 0, avail = 0, used = 0;
        std::uint16_t cursor = 0;
    } q_;
    Ram &ram_;
    struct CloseFile {
        void operator()(std::FILE* file) const noexcept { std::fclose(file); }
    };
    std::unique_ptr<std::FILE, CloseFile> disk_;
    std::uint64_t sectors_;
    bool notify();
    unsigned request(Bytes table, unsigned head);
};
} // namespace wuwacp

#pragma once

#include "wuwacp/memory/memory_interface.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

namespace wuwacp {

// Minimal polled and RX-interrupt 16550-style UART. The platform owns the MMIO base and
// access widths; this device sees only offsets and bytes.
class Uart {
public:
    using Sink = std::function<void(std::uint8_t)>;
    static constexpr std::size_t receive_capacity = 16;

    explicit Uart(Sink sink);

    [[nodiscard]] std::optional<std::uint8_t> read(std::uint64_t offset) noexcept;
    [[nodiscard]] bool write(std::uint64_t offset, std::uint8_t value);
    bool interrupt() const {return rx_enabled_ && rx_size_;}

    // Host-side injection. All bytes are queued in order, or none are.
    [[nodiscard]] bool enqueue_rx(std::span<const std::uint8_t> bytes) noexcept;
    [[nodiscard]] std::size_t rx_pending() const noexcept;
    void reset() noexcept;

private:
    std::array<std::uint8_t,2> divisor_{};
    std::uint8_t lcr_=0,mcr_=0,scratch_=0;
    bool rx_enabled_ = false;
    Sink sink_;
    std::array<std::uint8_t, receive_capacity> receive_{};
    std::size_t rx_head_ = 0;
    std::size_t rx_size_ = 0;
};

// Adapts the byte-only UART to an offset-addressed bus endpoint.
class UartEndpoint final : public MemoryInterface {
public:
    explicit UartEndpoint(Uart& uart) : uart_(uart) {}

    MemoryResult<std::uint8_t> read_u8(std::uint64_t offset, AccessType type) override;
    MemoryError write_u8(std::uint64_t offset, std::uint8_t value) override;
    MemoryResult<std::uint16_t> read_u16(std::uint64_t, AccessType) override;
    MemoryError write_u16(std::uint64_t, std::uint16_t) override;
    MemoryResult<std::uint32_t> read_u32(std::uint64_t, AccessType) override;
    MemoryError write_u32(std::uint64_t, std::uint32_t) override;
    MemoryResult<std::uint64_t> read_u64(std::uint64_t, AccessType) override;
    MemoryError write_u64(std::uint64_t, std::uint64_t) override;

private:
    Uart& uart_;
};

} // namespace wuwacp

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

namespace wuwacp {

// Minimal polled 16550-style UART. The platform owns the MMIO base and
// access widths; this device sees only offsets and bytes.
class Uart {
public:
    using Sink = std::function<void(std::uint8_t)>;
    static constexpr std::size_t receive_capacity = 16;

    explicit Uart(Sink sink);

    [[nodiscard]] std::optional<std::uint8_t> read(std::uint64_t offset) noexcept;
    [[nodiscard]] bool write(std::uint64_t offset, std::uint8_t value) const;

    // Host-side injection. All bytes are queued in order, or none are.
    [[nodiscard]] bool enqueue_rx(std::span<const std::uint8_t> bytes) noexcept;
    [[nodiscard]] std::size_t rx_pending() const noexcept;
    void reset() noexcept;

private:
    Sink sink_;
    std::array<std::uint8_t, receive_capacity> receive_{};
    std::size_t rx_head_ = 0;
    std::size_t rx_size_ = 0;
};

} // namespace wuwacp

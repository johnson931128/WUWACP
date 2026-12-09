#include "wuwacp/devices/uart.hpp"

#include <utility>

namespace wuwacp {
namespace {

// The same offset is the receive buffer on read and transmit holding on write.
constexpr std::uint64_t data_register = 0;
constexpr std::uint64_t line_status = 5;
constexpr std::uint8_t data_ready = 1U << 0;
constexpr std::uint8_t transmit_holding_empty = 1U << 5;
constexpr std::uint8_t transmitter_empty = 1U << 6;

} // namespace

Uart::Uart(Sink sink) : sink_(std::move(sink)) {}

std::optional<std::uint8_t> Uart::read(std::uint64_t offset) noexcept {
    if (offset == line_status) {
        // Status is a peek. TX drains immediately; RX ready follows the queue.
        constexpr std::uint8_t tx_ready = transmit_holding_empty | transmitter_empty;
        return rx_size_ == 0 ? tx_ready : static_cast<std::uint8_t>(tx_ready | data_ready);
    }
    if (offset != data_register) return std::nullopt;
    if (rx_size_ == 0) return std::uint8_t{0}; // Workbench convention: poll LSR first.

    const auto value = receive_[rx_head_];
    rx_head_ = (rx_head_ + 1) % receive_capacity;
    --rx_size_;
    return value;
}

bool Uart::write(std::uint64_t offset, std::uint8_t value) const {
    if (offset != data_register) return false;
    if (sink_) sink_(value);
    return true;
}

bool Uart::enqueue_rx(std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.size() > receive_capacity - rx_size_) return false;
    for (const auto byte : bytes) {
        const auto tail = (rx_head_ + rx_size_) % receive_capacity;
        receive_[tail] = byte;
        ++rx_size_;
    }
    return true;
}

std::size_t Uart::rx_pending() const noexcept {
    return rx_size_;
}

void Uart::reset() noexcept {
    rx_head_ = 0;
    rx_size_ = 0;
}

} // namespace wuwacp

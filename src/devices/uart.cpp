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
    if ((lcr_ & 128) && offset < 2)
        return divisor_[offset];
    if (offset == 2)
        return interrupt() ? 4 : 1;
    if (offset == 3)
        return lcr_;
    if (offset == 4)
        return mcr_;
    if (offset == 6)
        return 0;
    if (offset == 7)
        return scratch_;
    if (offset == 1)
        return rx_enabled_;
    if (offset == line_status) {
        // Status is a peek. TX drains immediately; RX ready follows the queue.
        constexpr std::uint8_t tx_ready = transmit_holding_empty | transmitter_empty;
        return rx_size_ == 0 ? tx_ready : static_cast<std::uint8_t>(tx_ready | data_ready);
    }
    if (offset != data_register)
        return std::nullopt;
    if (rx_size_ == 0)
        return std::uint8_t{0}; // Workbench convention: poll LSR first.

    const auto value = receive_[rx_head_];
    rx_head_ = (rx_head_ + 1) % receive_capacity;
    --rx_size_;
    return value;
}

bool Uart::write(std::uint64_t offset, std::uint8_t value) {
    if ((lcr_ & 128) && offset < 2) {
        divisor_[offset] = value;
        return true;
    }
    if (offset == 2) {
        if (value & 2)
            rx_head_ = rx_size_ = 0;
        return true;
    }
    if (offset == 3) {
        lcr_ = value;
        return true;
    }
    if (offset == 4) {
        mcr_ = value;
        return true;
    }
    if (offset == 7) {
        scratch_ = value;
        return true;
    }
    if (offset == 1) {
        rx_enabled_ = value & 1;
        return true;
    }
    if (offset != data_register)
        return false;
    if (sink_)
        sink_(value);
    return true;
}

bool Uart::enqueue_rx(std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.size() > receive_capacity - rx_size_)
        return false;
    for (const auto byte : bytes) {
        const auto tail = (rx_head_ + rx_size_) % receive_capacity;
        receive_[tail] = byte;
        ++rx_size_;
    }
    return true;
}

std::size_t Uart::rx_pending() const noexcept { return rx_size_; }

void Uart::reset() noexcept {
    divisor_ = {};
    lcr_ = mcr_ = scratch_ = 0;
    rx_enabled_ = false;
    rx_head_ = 0;
    rx_size_ = 0;
}

MemoryResult<std::uint8_t> UartEndpoint::read_u8(std::uint64_t offset, AccessType type) {
    if (type == AccessType::Load) {
        const auto value = uart_.read(offset);
        if (value)
            return MemoryResult<std::uint8_t>::success(*value);
    }
    return MemoryResult<std::uint8_t>::failure(MemoryError::AccessFault);
}
MemoryError UartEndpoint::write_u8(std::uint64_t offset, std::uint8_t value) {
    return uart_.write(offset, value) ? MemoryError::None : MemoryError::AccessFault;
}
MemoryResult<std::uint16_t> UartEndpoint::read_u16(std::uint64_t, AccessType) {
    return MemoryResult<std::uint16_t>::failure(MemoryError::AccessFault);
}
MemoryError UartEndpoint::write_u16(std::uint64_t, std::uint16_t) { return MemoryError::AccessFault; }
MemoryResult<std::uint32_t> UartEndpoint::read_u32(std::uint64_t, AccessType) {
    return MemoryResult<std::uint32_t>::failure(MemoryError::AccessFault);
}
MemoryError UartEndpoint::write_u32(std::uint64_t, std::uint32_t) { return MemoryError::AccessFault; }
MemoryResult<std::uint64_t> UartEndpoint::read_u64(std::uint64_t, AccessType) {
    return MemoryResult<std::uint64_t>::failure(MemoryError::AccessFault);
}
MemoryError UartEndpoint::write_u64(std::uint64_t, std::uint64_t) { return MemoryError::AccessFault; }
} // namespace wuwacp

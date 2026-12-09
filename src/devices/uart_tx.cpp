#include "wuwacp/devices/uart_tx.hpp"

#include <utility>

namespace wuwacp {
namespace {

constexpr std::uint64_t transmit_holding = 0;
constexpr std::uint64_t line_status = 5;
constexpr std::uint8_t transmit_holding_empty = 1U << 5;
constexpr std::uint8_t transmitter_empty = 1U << 6;

} // namespace

UartTx::UartTx(Sink sink) : sink_(std::move(sink)) {}

std::optional<std::uint8_t> UartTx::read(std::uint64_t offset) const noexcept {
    if (offset != line_status) return std::nullopt;
    // The teaching model drains each byte immediately, without a baud clock.
    return transmit_holding_empty | transmitter_empty;
}

bool UartTx::write(std::uint64_t offset, std::uint8_t value) const {
    if (offset != transmit_holding) return false;
    if (sink_) sink_(value);
    return true;
}

} // namespace wuwacp

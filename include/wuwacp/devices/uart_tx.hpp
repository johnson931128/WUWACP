#pragma once

#include <cstdint>
#include <functional>
#include <optional>

namespace wuwacp {

// Minimal 16550-style transmit path. The platform owns the MMIO base and
// access widths; this device sees only offsets and bytes.
class UartTx {
public:
    using Sink = std::function<void(std::uint8_t)>;

    explicit UartTx(Sink sink);

    [[nodiscard]] std::optional<std::uint8_t> read(std::uint64_t offset) const noexcept;
    [[nodiscard]] bool write(std::uint64_t offset, std::uint8_t value) const;

private:
    Sink sink_;
};

} // namespace wuwacp

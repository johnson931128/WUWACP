#pragma once

#include "wuwacp/cpu/hart.hpp"
#include "wuwacp/devices/uart.hpp"

#include <string>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace wuwacp {

enum class BootMode { Bare, Direct, Firmware };
// Single-hart platform. The host owns the serial output sink.
class Machine final {
public:
    static constexpr std::uint64_t ram_base = 0x80000000;
    static constexpr std::size_t ram_size = 1024 * 1024;
    static constexpr std::size_t direct_size = 128 * ram_size;
    static constexpr std::size_t dtb_offset = direct_size - 2 * ram_size;
    static constexpr std::uint64_t uart_base = 0x10000000;
    static constexpr std::uint64_t uart_extent = 0x100;

    // Reject oversized images and odd or out-of-RAM entries with std::invalid_argument.
    explicit Machine(std::vector<std::uint8_t> image, Uart::Sink sink = {},
                     std::uint64_t entry = ram_base, BootMode mode = BootMode::Bare,
                     const std::string& disk = {}, std::vector<std::uint8_t> flash = {});
    ~Machine();
    Machine(const Machine&) = delete;
    Machine& operator=(const Machine&) = delete;

    std::uint64_t machine_timer_interrupts() const noexcept;
    std::uint64_t timer_wakeups() const noexcept;
    std::uint64_t timer_interrupts() const noexcept;
    void reset();
    // Direct mode routes traps and counts idle slots against the budget. Other modes stop on traps.
    [[nodiscard]] unsigned run(unsigned budget);
    [[nodiscard]] bool step() { return run(1) == 1; }
    [[nodiscard]] const Hart& hart() const noexcept { return hart_; }
    [[nodiscard]] const std::optional<StepResult>& last_step() const noexcept { return last_; }

    [[nodiscard]] bool enqueue_rx(std::span<const std::uint8_t> bytes) noexcept;
    [[nodiscard]] std::size_t rx_pending() const noexcept;
    // Physical RAM only. Debugger reads must never trigger MMIO.
    [[nodiscard]] bool read_ram(std::uint64_t address, std::span<std::uint8_t> out) const;

private:
    struct Platform;
    std::unique_ptr<Platform> platform_;
    Hart hart_;
    std::optional<StepResult> last_;
};

} // namespace wuwacp

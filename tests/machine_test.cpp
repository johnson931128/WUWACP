#include "wuwacp/machine.hpp"

#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {

using wuwacp::Machine;
int failures = 0;

void check(bool condition, std::string_view description) {
    if (!condition) {
        std::cerr << "[FAIL] " << description << '\n';
        ++failures;
    }
}

void test_execution_and_reset() {
    std::vector<std::uint8_t> tx;
    Machine machine({
        0xb7, 0x02, 0x00, 0x10, // lui t0, 0x10000
        0x03, 0xc3, 0x02, 0x00, // lbu t1, 0(t0)
        0x97, 0x03, 0x00, 0x00, // auipc t2, 0
        0x23, 0x8c, 0x63, 0x00, // sb t1, 24(t2)
        0xa3, 0x0f, 0x61, 0xfe, // sb t1, -1(sp)
        0x23, 0x80, 0x62, 0x00, // sb t1, 0(t0)
        0x73, 0x00, 0x10, 0x00, // ebreak
        0, 0, 0, 0, 0xab
    }, [&](std::uint8_t byte) { tx.push_back(byte); });

    constexpr auto base = Machine::ram_base;
    constexpr auto top = base + Machine::ram_size;
    check(machine.hart().pc() == base && machine.hart().read_register(2) == top, "PC and SP");
    check(machine.run(0) == 0 && !machine.last_step(), "zero budget");
    check(machine.enqueue_rx(std::array<std::uint8_t, 2>{0xca, 0xfe}), "queue RX");
    std::array<std::uint8_t, 1> byte{};
    check(!machine.read_ram(Machine::uart_base, byte) && machine.rx_pending() == 2, "no MMIO peek");
    check(machine.step() && machine.hart().pc() == base + 4, "single step");
    check(machine.run(4) == 4 && tx.empty() && machine.rx_pending() == 1, "stop before TX");
    check(machine.read_ram(base + 32, byte) && byte[0] == 0xca, "guest overwrote image");
    check(machine.read_ram(top - 1, byte) && byte[0] == 0xca, "last RAM byte");
    check(machine.run(10) == 1 && tx == std::vector<std::uint8_t>{0xca}, "TX before trap");
    const auto& last = machine.last_step();
    check(last && last->trap && last->trap->cause == wuwacp::ExceptionCode::Breakpoint
          && machine.hart().pc() == base + 24, "breakpoint retained");
    check(!machine.step() && machine.run(2) == 0 && tx.size() == 1, "halted until reset");

    machine.reset();
    check(!machine.last_step() && machine.rx_pending() == 0 && machine.hart().pc() == base
          && machine.hart().read_register(6) == 0, "clear trap, RX and registers");
    check(machine.read_ram(base + 32, byte) && byte[0] == 0xab, "restore image");
    check(machine.read_ram(top - 1, byte) && byte[0] == 0, "clear stack");
    check(machine.run(6) == 6 && tx == std::vector<std::uint8_t>{0xca, 0}, "reuse UART after reset");
}

void test_bounds() {
    Machine machine(std::vector<std::uint8_t>(Machine::ram_size, 0xaa));
    std::array<std::uint8_t, 2> bytes{};
    constexpr auto top = Machine::ram_base + Machine::ram_size;
    check(machine.read_ram(top - 2, bytes) && bytes[1] == 0xaa, "exact fit");
    check(!machine.read_ram(top - 1, bytes) && !machine.read_ram(Machine::ram_base - 1, bytes)
          && !machine.read_ram(std::numeric_limits<std::uint64_t>::max(), bytes), "invalid views");
    try {
        Machine oversized(std::vector<std::uint8_t>(Machine::ram_size + 1));
        check(false, "reject oversized image");
    } catch (const std::invalid_argument&) {
        // Expected.
    }
}

} // namespace

int main() {
    test_execution_and_reset();
    test_bounds();
    Machine alternate({0, 0, 0x01, 0}, {}, Machine::ram_base + 2);
    check(alternate.step(), "execute compressed nop at alternate entry");
    alternate.reset();
    check(alternate.hart().pc() == Machine::ram_base + 2, "restore alternate entry");
    return failures == 0 ? 0 : 1;
}

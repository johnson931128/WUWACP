#include "wuwacp/direct_boot.hpp"
#include "wuwacp/devices/timer.hpp"
#include "wuwacp/machine.hpp"
#include "wuwacp/devices/plic.hpp"
#include "wuwacp/devices/virtio_block.hpp"
#include <string_view>

namespace wuwacp {
namespace {
using Buffer = std::vector<std::uint8_t>;
void word(Buffer &b, std::uint32_t v) {
    for (int shift = 24; shift >= 0; shift -= 8)
        b.push_back(static_cast<std::uint8_t>(v >> shift));
}
void text(Buffer &b, std::string_view v) {
    b.insert(b.end(), v.begin(), v.end());
    b.push_back(0);
}
struct Tree {
    Buffer nodes, names;
    void align() {
        while (nodes.size() % 4)
            nodes.push_back(0);
    }
    void begin(std::string_view name) {
        word(nodes, 1);
        text(nodes, name);
        align();
    }
    void end() { word(nodes, 2); }
    void property(std::string_view key, unsigned size) {
        word(nodes, 3);
        word(nodes, size);
        word(nodes, static_cast<unsigned>(names.size()));
        text(names, key);
    }
    void cells(std::string_view key, std::initializer_list<unsigned> values) {
        property(key, static_cast<unsigned>(4 * values.size()));
        for (auto v : values)
            word(nodes, v);
    }
    void string(std::string_view key, std::string_view value) {
        property(key, static_cast<unsigned>(value.size() + 1));
        text(nodes, value);
        align();
    }
    Buffer finish() {
        word(nodes, 9);
        const auto n = static_cast<unsigned>(nodes.size()), s = static_cast<unsigned>(names.size());
        Buffer result;
        // FDT v17 header and a terminating 16-byte reservation entry.
        for (auto v : {0xd00dfeedu, 56 + n + s, 56u, 56 + n, 40u, 17u, 16u, 0u, s, n})
            word(result, v);
        result.resize(56);
        result.insert(result.end(), nodes.begin(), nodes.end());
        result.insert(result.end(), names.begin(), names.end());
        return result;
    }
};
} // namespace
Buffer device_tree(bool disk) {
    Tree t;
    t.begin("");
    t.cells("#address-cells", {2});
    t.cells("#size-cells", {2});
    t.string("compatible", "wuwacp,virt");
    t.begin("memory@80000000");
    t.string("device_type", "memory");
    t.cells("reg", {0, Machine::ram_base, 0, Machine::direct_size});
    t.end();
    t.begin("cpus");
    t.cells("#address-cells", {1});
    t.cells("#size-cells", {0});
    t.cells("timebase-frequency", {Timer::frequency});
    t.begin("cpu@0");
    t.string("device_type", "cpu");
    t.string("compatible", "riscv");
    t.string("status", "okay");
    t.cells("reg", {0});
    t.begin("interrupt-controller");
    t.string("compatible", "riscv,cpu-intc");
    t.cells("#interrupt-cells", {1});
    t.cells("interrupt-controller", {});
    t.cells("phandle", {1});
    t.end();
    t.end();
    t.end();
    t.begin("plic@c000000");
    t.string("compatible", "riscv,plic0");
    t.cells("reg", {0, Plic::base, 0, Plic::extent});
    t.cells("interrupt-controller", {});
    t.cells("#interrupt-cells", {1});
    t.cells("phandle", {2});
    t.cells("interrupts-extended", {1, 9});
    t.cells("riscv,ndev", {31});
    t.end();
    if (disk) {
        t.begin("virtio@10001000");
        t.string("compatible", "virtio,mmio");
        t.cells("reg", {0, VirtioBlock::base, 0, VirtioBlock::extent});
        t.cells("interrupt-parent", {2});
        t.cells("interrupts", {1});
        t.end();
    }
    t.begin("uart@10000000");
    t.cells("interrupt-parent", {2});
    t.cells("interrupts", {10});
    t.string("compatible", "ns16550a");
    t.cells("reg", {0, Machine::uart_base, 0, Machine::uart_extent});
    t.end();
    t.end();
    return t.finish();
}

void direct_sbi(Hart &h, std::uint64_t &deadline) {
    constexpr auto base = 0x10u, timer = 0x54494d45u;
    const auto ext = h.read_register(17), fn = h.read_register(16), arg = h.read_register(10);
    std::uint64_t error = 0, value = 0;
    if (ext == base && fn <= 6) {
        if (fn == 0)
            value = 2; // SBI 0.2
        if (fn == 3)
            value = arg == base || arg == timer;
    } else if (ext == timer && fn == 0)
        deadline = arg;
    else
        error = static_cast<std::uint64_t>(-2);
    h.write_register(10, error);
    h.write_register(11, value);
    h.set_pc(h.pc() + 4);
}
} // namespace wuwacp

#include "wuwacp/devices/timer.hpp"
#include "wuwacp/devices/plic.hpp"
#include "wuwacp/devices/virtio_block.hpp"
#include "wuwacp/memory/mmu.hpp"
#include "wuwacp/memory/ram.hpp"
#include "wuwacp/direct_boot.hpp"
#include "wuwacp/machine.hpp"
#include "wuwacp/memory/physical_bus.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace wuwacp {
struct Machine::Platform {
    const std::vector<std::uint8_t> image;
    const std::uint64_t entry;
    const bool direct;
    const std::size_t size;
    Timer timer;
    Ram ram;
    Uart uart;
    UartEndpoint endpoint;
    Plic plic;
    std::optional<VirtioBlock> block;
    PhysicalBus bus;

    Platform(std::vector<std::uint8_t> bytes, Uart::Sink sink, std::uint64_t pc, bool boot,
             const std::string &disk)
        : image(std::move(bytes)), entry(pc), direct(boot), size(boot ? direct_size : ram_size),
          ram(size), uart(std::move(sink)), endpoint(uart) {
        if (image.size() > (boot ? dtb_offset : ram_size))
            throw std::invalid_argument("Flat image exceeds RAM");
        if (entry < ram_base || entry - ram_base >= (boot ? dtb_offset : ram_size) || entry % 2 != 0) {
            throw std::invalid_argument("Invalid machine entry point");
        }
        if (direct && !bus.map(Plic::base, Plic::extent, plic))
            throw std::logic_error("Invalid PLIC mapping");
        if (!disk.empty()) {
            if (!direct)
                throw std::invalid_argument("Disk requires direct mode");
            block.emplace(ram, disk);
            if (!bus.map(VirtioBlock::base, VirtioBlock::extent, *block))
                throw std::logic_error("Invalid disk mapping");
        }
        if (!bus.map(ram_base, size, ram) || !bus.map(uart_base, uart_extent, endpoint)) {
            throw std::logic_error("Invalid machine memory map");
        }
    }
};

Machine::Machine(std::vector<std::uint8_t> image, Uart::Sink sink, std::uint64_t entry, bool direct,
                 const std::string &disk)
    : platform_(std::make_unique<Platform>(std::move(image), std::move(sink), entry, direct, disk)) {
    reset();
}

Machine::~Machine() = default;

void Machine::reset() {
    platform_->ram.reset(platform_->image);
    platform_->uart.reset();
    hart_.reset(platform_->entry);
    if (platform_->direct) {
        platform_->timer = {};
        platform_->plic = {};
        if (platform_->block)
            platform_->block->reset();
        const auto tree = device_tree(platform_->block.has_value());
        for (std::size_t i = 0; i < tree.size(); ++i) {
            if (platform_->ram.write_u8(dtb_offset + i, tree[i]) != MemoryError::None)
                throw std::logic_error("DTB exceeds RAM");
        }
        hart_.write_register(11, ram_base + dtb_offset);
        auto &c = hart_.csrs();
        c.mode = Mode::Supervisor;
        c.reg[csr_addr::kMedeleg] = 0xb1ff; // Exception delegation, excluding S-mode ECALL.
        c.reg[csr_addr::kMideleg] = status::supervisor_irqs;
        c.reg[csr_addr::kMcounteren] = 7;
    } else {
        hart_.write_register(2, ram_base + ram_size);
    }
    last_.reset();
}

unsigned Machine::run(unsigned budget) {
    Mmu mmu(platform_->bus, hart_.csrs());
    unsigned retired = 0;
    for (unsigned attempts = 0; attempts < budget; ++attempts) {
        if (!platform_->direct && last_ && !last_->retired())
            break;
        auto &c = hart_.csrs();
        auto &timer = platform_->timer;
        timer.tick(c);
        if (platform_->direct) {
            auto &plic = platform_->plic;
            plic.line(10, platform_->uart.interrupt());
            plic.line(1, platform_->block && platform_->block->interrupt());
            constexpr auto seip = 1ULL << 9;
            if (plic.asserted())
                c.reg[csr_addr::kMip] |= seip;
            else
                c.reg[csr_addr::kMip] &= ~seip;
            if (hart_.waiting && !(c.reg[csr_addr::kMie] & c.reg[csr_addr::kMip]))
                continue;
            if (hart_.waiting && (c.reg[csr_addr::kMie] & c.reg[csr_addr::kMip] & Timer::stip))
                ++timer.wakeups;
            hart_.waiting = false;
            if (const auto code = hart_.pending_interrupt()) {
                if (code == 5)
                    ++timer.delivered;
                hart_.enter_trap((1ULL << 63) | code, 0);
                continue;
            }
        }
        last_ = hart_.step(mmu);
        if (last_->retired()) {
            ++retired;
        } else if (platform_->direct) {
            const auto trap = *last_->trap;
            if (trap.cause == ExceptionCode::EnvironmentCallFromSMode) {
                direct_sbi(hart_, timer.deadline);
                timer.set(c, timer.deadline);
            } else {
                hart_.enter_trap(static_cast<std::uint64_t>(trap.cause), trap.tval);
            }
        }
    }
    return retired;
}

std::uint64_t Machine::timer_wakeups() const noexcept { return platform_->timer.wakeups; }
std::uint64_t Machine::timer_interrupts() const noexcept { return platform_->timer.delivered; }

bool Machine::enqueue_rx(std::span<const std::uint8_t> bytes) noexcept {
    return platform_->uart.enqueue_rx(bytes);
}

std::size_t Machine::rx_pending() const noexcept { return platform_->uart.rx_pending(); }

bool Machine::read_ram(std::uint64_t address, std::span<std::uint8_t> out) const {
    return address >= ram_base && platform_->ram.inspect(address - ram_base, out);
}

} // namespace wuwacp

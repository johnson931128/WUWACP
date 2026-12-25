#include "wuwacp/devices/timer.hpp"
#include "wuwacp/devices/clint.hpp"
#include "wuwacp/memory/rom.hpp"
#include "wuwacp/devices/plic.hpp"
#include "wuwacp/devices/virtio_block.hpp"
#include "wuwacp/memory/mmu.hpp"
#include "wuwacp/memory/ram.hpp"
#include "wuwacp/direct_boot.hpp"
#include "wuwacp/device_tree.hpp"
#include "wuwacp/machine.hpp"
#include "wuwacp/memory/physical_bus.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace wuwacp {
// Empty virtio-mmio transports expose device ID zero.
namespace {
class EmptySlot final : public Mmio32 {
  public:
    std::uint32_t read(std::uint32_t offset) override {
        switch (offset % VirtioBlock::extent) {
        case 0:
            return 0x74726976;
        case 4:
            return 2;
        default:
            return 0;
        }
    }
    void write(std::uint32_t, std::uint32_t) override {}
};
} // namespace
struct Machine::Platform {
    const std::vector<std::uint8_t> image;
    const std::uint64_t entry;
    const BootMode mode;
    const bool system;
    Clint clint;
    std::optional<Rom> reset_rom, flash;
    EmptySlot empty;
    const std::size_t size;
    Timer timer;
    Ram ram;
    Uart uart;
    UartEndpoint endpoint;
    Plic plic;
    std::optional<VirtioBlock> block;
    PhysicalBus bus;

    Platform(std::vector<std::uint8_t> bytes, Uart::Sink sink, std::uint64_t pc, BootMode boot,
             const std::string &disk, std::vector<std::uint8_t> loader)
        : image(std::move(bytes)), entry(pc), mode(boot), system(mode != BootMode::Bare),
          size(system ? direct_size : ram_size), ram(size), uart(std::move(sink)), endpoint(uart) {
        if (image.size() > (system ? dtb_offset : ram_size))
            throw std::invalid_argument("Flat image exceeds RAM");
        if (entry < ram_base || entry - ram_base >= (system ? dtb_offset : ram_size) || entry % 2 != 0) {
            throw std::invalid_argument("Invalid machine entry point");
        }
        if (mode == BootMode::Firmware) {
            if (loader.size() != Rom::flash_size || disk.empty() || image.empty() ||
                image.size() > 2 * ram_size || entry != ram_base)
                throw std::invalid_argument(
                    "Firmware requires a raw OpenSBI image, 32 MiB flash and disk");
            reset_rom.emplace(Rom::reset_rom(ram_base, ram_base + dtb_offset));
            flash.emplace(std::move(loader));
            if (!bus.map(Rom::reset_base, 4096, *reset_rom) ||
                !bus.map(Rom::flash_base, Rom::flash_size, *flash) ||
                !bus.map(Clint::base, Clint::extent, clint) ||
                !bus.map(VirtioBlock::base + VirtioBlock::extent, 7 * VirtioBlock::extent, empty))
                throw std::logic_error("Invalid firmware map");
        }
        if (system && !bus.map(Plic::base, Plic::extent, plic))
            throw std::logic_error("Invalid PLIC mapping");
        if (!disk.empty()) {
            if (!system)
                throw std::invalid_argument("Disk requires a system boot mode");
            block.emplace(ram, disk);
            if (!bus.map(VirtioBlock::base, VirtioBlock::extent, *block))
                throw std::logic_error("Invalid disk mapping");
        }
        if (!bus.map(ram_base, size, ram) || !bus.map(uart_base, uart_extent, endpoint)) {
            throw std::logic_error("Invalid machine memory map");
        }
    }
};

Machine::Machine(std::vector<std::uint8_t> image, Uart::Sink sink, std::uint64_t entry, BootMode mode,
                 const std::string &disk, std::vector<std::uint8_t> flash)
    : platform_(std::make_unique<Platform>(std::move(image), std::move(sink), entry, mode, disk,
                                           std::move(flash))) {
    reset();
}

Machine::~Machine() = default;

void Machine::reset() {
    platform_->ram.reset(platform_->image);
    platform_->uart.reset();
    const bool firmware = platform_->mode == BootMode::Firmware;
    hart_.reset(firmware ? Rom::reset_base : platform_->entry);
    last_.reset();
    if (platform_->system) {
        platform_->timer = {};
        platform_->plic = {};
        if (platform_->block)
            platform_->block->reset();
        const auto tree = device_tree(platform_->block.has_value(), firmware);
        for (std::size_t i = 0; i < tree.size(); ++i) {
            if (platform_->ram.write_u8(dtb_offset + i, tree[i]) != MemoryError::None)
                throw std::logic_error("DTB exceeds RAM");
        }
        if (firmware) {
            platform_->clint = {};
            hart_.csrs().pmp.enabled = true;
            return;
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
}

unsigned Machine::run(unsigned budget) {
    Mmu mmu(platform_->bus, hart_.csrs());
    unsigned retired = 0;
    for (unsigned attempts = 0; attempts < budget; ++attempts) {
        if (!platform_->system && last_ && !last_->retired())
            break;
        auto &c = hart_.csrs();
        auto &timer = platform_->timer;
        if (platform_->mode == BootMode::Firmware)
            platform_->clint.tick(c);
        else
            timer.tick(c);
        if (platform_->system) {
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
            if (hart_.waiting &&
                (c.reg[csr_addr::kMie] & c.reg[csr_addr::kMip] & (Timer::stip | (1u << 7))))
                ++timer.wakeups;
            hart_.waiting = false;
            if (const auto code = hart_.pending_interrupt()) {
                if (code == 7)
                    ++platform_->clint.delivered;
                if (code == 5)
                    ++timer.delivered;
                hart_.enter_trap((1ULL << 63) | code, 0);
                continue;
            }
        }
        last_ = hart_.step(mmu);
        if (last_->retired()) {
            ++retired;
        } else if (platform_->system) {
            const auto trap = *last_->trap;
            if (platform_->mode == BootMode::Direct &&
                trap.cause == ExceptionCode::EnvironmentCallFromSMode) {
                direct_sbi(hart_, timer.deadline);
                timer.set(c, timer.deadline);
            } else {
                hart_.enter_trap(static_cast<std::uint64_t>(trap.cause), trap.tval);
            }
        }
    }
    return retired;
}

std::uint64_t Machine::machine_timer_interrupts() const noexcept { return platform_->clint.delivered; }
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

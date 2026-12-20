#include "wuwacp/machine.hpp"
#include "wuwacp/memory/physical_bus.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace wuwacp {
namespace {

class Ram final : public MemoryInterface {
public:
    void reset(const std::vector<std::uint8_t>& image) {
        bytes_ = image;
        bytes_.resize(Machine::ram_size);
    }

    bool inspect(std::uint64_t offset, std::span<std::uint8_t> out) const {
        if (offset >= bytes_.size() || out.size() > bytes_.size() - offset) return false;
        std::copy_n(bytes_.data() + offset, out.size(), out.begin());
        return true;
    }

    MemoryResult<std::uint8_t> read_u8(std::uint64_t a, AccessType) override { return read<std::uint8_t>(a); }
    MemoryResult<std::uint16_t> read_u16(std::uint64_t a, AccessType) override { return read<std::uint16_t>(a); }
    MemoryResult<std::uint32_t> read_u32(std::uint64_t a, AccessType) override { return read<std::uint32_t>(a); }
    MemoryResult<std::uint64_t> read_u64(std::uint64_t a, AccessType) override { return read<std::uint64_t>(a); }

    MemoryError write_u8(std::uint64_t a, std::uint8_t v) override { return write(a, v); }
    MemoryError write_u16(std::uint64_t a, std::uint16_t v) override { return write(a, v); }
    MemoryError write_u32(std::uint64_t a, std::uint32_t v) override { return write(a, v); }
    MemoryError write_u64(std::uint64_t a, std::uint64_t v) override { return write(a, v); }

private:
    static MemoryError check(std::uint64_t offset, std::size_t width) {
        if (offset % width != 0) {
            return MemoryError::Misaligned;
        }
        if (offset > Machine::ram_size - width) {
            return MemoryError::AccessFault;
        }
        return MemoryError::None;
    }

    template<class T>
    MemoryResult<T> read(std::uint64_t offset) const {
        const auto error = check(offset, sizeof(T));
        if (error != MemoryError::None) {
            return MemoryResult<T>::failure(error);
        }
        const auto index = static_cast<std::size_t>(offset);
        std::uint64_t value = 0;
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            value |= static_cast<std::uint64_t>(bytes_[index + i]) << (8 * i);
        }
        return MemoryResult<T>::success(static_cast<T>(value));
    }

    template<class T>
    MemoryError write(std::uint64_t offset, T value) {
        const auto error = check(offset, sizeof(T));
        if (error != MemoryError::None) {
            return error;
        }
        const auto index = static_cast<std::size_t>(offset);
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            bytes_[index + i] = static_cast<std::uint8_t>(value >> (8 * i));
        }
        return MemoryError::None;
    }

    std::vector<std::uint8_t> bytes_;
};

// Adapts the byte-only UART to an offset-addressed bus endpoint.
class UartEndpoint final : public MemoryInterface {
public:
    explicit UartEndpoint(Uart& uart) : uart_(uart) {}

    MemoryResult<std::uint8_t> read_u8(std::uint64_t offset, AccessType type) override {
        if (type == AccessType::Load) {
            const auto value = uart_.read(offset);
            if (value) return MemoryResult<std::uint8_t>::success(*value);
        }
        return MemoryResult<std::uint8_t>::failure(MemoryError::AccessFault);
    }

    MemoryError write_u8(std::uint64_t offset, std::uint8_t value) override {
        return uart_.write(offset, value) ? MemoryError::None : MemoryError::AccessFault;
    }

    MemoryResult<std::uint16_t> read_u16(std::uint64_t, AccessType) override {
        return MemoryResult<std::uint16_t>::failure(MemoryError::AccessFault);
    }
    MemoryError write_u16(std::uint64_t, std::uint16_t) override {
        return MemoryError::AccessFault;
    }

    MemoryResult<std::uint32_t> read_u32(std::uint64_t, AccessType) override {
        return MemoryResult<std::uint32_t>::failure(MemoryError::AccessFault);
    }
    MemoryError write_u32(std::uint64_t, std::uint32_t) override {
        return MemoryError::AccessFault;
    }

    MemoryResult<std::uint64_t> read_u64(std::uint64_t, AccessType) override {
        return MemoryResult<std::uint64_t>::failure(MemoryError::AccessFault);
    }
    MemoryError write_u64(std::uint64_t, std::uint64_t) override {
        return MemoryError::AccessFault;
    }

private:
    Uart& uart_;
};

} // namespace

struct Machine::Platform {
    const std::vector<std::uint8_t> image;
    const std::uint64_t entry;
    Ram ram;
    Uart uart;
    UartEndpoint endpoint;
    PhysicalBus bus;

    Platform(std::vector<std::uint8_t> bytes, Uart::Sink sink, std::uint64_t pc)
        : image(std::move(bytes)), entry(pc), uart(std::move(sink)), endpoint(uart) {
        if (image.size() > ram_size) throw std::invalid_argument("Flat image exceeds RAM");
        if (entry < ram_base || entry - ram_base >= ram_size || entry % 2 != 0) {
            throw std::invalid_argument("Invalid machine entry point");
        }
        if (!bus.map(ram_base, ram_size, ram) || !bus.map(uart_base, uart_extent, endpoint)) {
            throw std::logic_error("Invalid machine memory map");
        }
    }
};

Machine::Machine(std::vector<std::uint8_t> image, Uart::Sink sink, std::uint64_t entry)
    : platform_(std::make_unique<Platform>(std::move(image), std::move(sink), entry)) {
    reset();
}

Machine::~Machine() = default;

void Machine::reset() {
    platform_->ram.reset(platform_->image);
    platform_->uart.reset();
    hart_.reset(platform_->entry);
    hart_.write_register(2, ram_base + ram_size); // Initial stack pointer.
    last_.reset();
}

unsigned Machine::run(unsigned budget) {
    unsigned retired = 0;
    while (retired < budget && (!last_ || last_->retired())) {
        last_ = hart_.step(platform_->bus);
        if (last_->retired()) ++retired;
    }
    return retired;
}

bool Machine::enqueue_rx(std::span<const std::uint8_t> bytes) noexcept {
    return platform_->uart.enqueue_rx(bytes);
}

std::size_t Machine::rx_pending() const noexcept {
    return platform_->uart.rx_pending();
}

bool Machine::read_ram(std::uint64_t address, std::span<std::uint8_t> out) const {
    return address >= ram_base && platform_->ram.inspect(address - ram_base, out);
}

} // namespace wuwacp

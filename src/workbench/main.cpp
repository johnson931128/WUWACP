#include "wuwacp/cpu/hart.hpp"
#include "wuwacp/devices/uart.hpp"

#include <charconv>
#include <cstdint>
#include <deque>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using wuwacp::AccessType;
using wuwacp::MemoryError;
using wuwacp::MemoryResult;

constexpr std::uint64_t origin = 0x80000000;
constexpr std::size_t ram_size = 1024 * 1024;
constexpr std::size_t image_limit = ram_size - 64 * 1024;
constexpr unsigned run_limit = 100000;
// QEMU virt's UART0 MMIO window.
constexpr std::uint64_t uart_base = 0x10000000;
constexpr std::uint64_t uart_extent = 0x100;
constexpr std::size_t log_capacity = 4096;

class Ram final : public wuwacp::MemoryInterface {
public:
    explicit Ram(const std::vector<std::uint8_t>& image) : bytes_(image) {
        bytes_.resize(ram_size);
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
    static MemoryError check(std::uint64_t addr, std::size_t width) {
        if (addr % width != 0) {
            return MemoryError::Misaligned;
        }
        if (addr < origin || addr - origin > ram_size - width) {
            return MemoryError::AccessFault;
        }
        return MemoryError::None;
    }

    template<class T>
    MemoryResult<T> read(std::uint64_t addr) const {
        const auto error = check(addr, sizeof(T));
        if (error != MemoryError::None) {
            return MemoryResult<T>::failure(error);
        }
        const auto offset = static_cast<std::size_t>(addr - origin);
        std::uint64_t value = 0;
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            value |= static_cast<std::uint64_t>(bytes_[offset + i]) << (8 * i);
        }
        return MemoryResult<T>::success(static_cast<T>(value));
    }

    template<class T>
    MemoryError write(std::uint64_t addr, T value) {
        const auto error = check(addr, sizeof(T));
        if (error != MemoryError::None) {
            return error;
        }
        const auto offset = static_cast<std::size_t>(addr - origin);
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            bytes_[offset + i] = static_cast<std::uint8_t>(value >> (8 * i));
        }
        return MemoryError::None;
    }

    std::vector<std::uint8_t> bytes_;
};

class WorkbenchBus final : public wuwacp::MemoryInterface {
public:
    WorkbenchBus(Ram& ram, wuwacp::Uart& uart) : ram_(ram), uart_(uart) {}

    MemoryResult<std::uint8_t> read_u8(std::uint64_t addr, AccessType type) override {
        if (!in_uart(addr)) return ram_.read_u8(addr, type);
        if (type == AccessType::Load) {
            const auto value = uart_.read(addr - uart_base);
            if (value) return MemoryResult<std::uint8_t>::success(*value);
        }
        return MemoryResult<std::uint8_t>::failure(MemoryError::AccessFault);
    }

    MemoryError write_u8(std::uint64_t addr, std::uint8_t value) override {
        if (!in_uart(addr)) return ram_.write_u8(addr, value);
        return uart_.write(addr - uart_base, value) ? MemoryError::None : MemoryError::AccessFault;
    }

    MemoryResult<std::uint16_t> read_u16(std::uint64_t addr, AccessType type) override {
        if (in_uart(addr)) return MemoryResult<std::uint16_t>::failure(MemoryError::AccessFault);
        return ram_.read_u16(addr, type);
    }
    MemoryError write_u16(std::uint64_t addr, std::uint16_t value) override {
        if (in_uart(addr)) return MemoryError::AccessFault;
        return ram_.write_u16(addr, value);
    }

    MemoryResult<std::uint32_t> read_u32(std::uint64_t addr, AccessType type) override {
        if (in_uart(addr)) return MemoryResult<std::uint32_t>::failure(MemoryError::AccessFault);
        return ram_.read_u32(addr, type);
    }
    MemoryError write_u32(std::uint64_t addr, std::uint32_t value) override {
        if (in_uart(addr)) return MemoryError::AccessFault;
        return ram_.write_u32(addr, value);
    }

    MemoryResult<std::uint64_t> read_u64(std::uint64_t addr, AccessType type) override {
        if (in_uart(addr)) return MemoryResult<std::uint64_t>::failure(MemoryError::AccessFault);
        return ram_.read_u64(addr, type);
    }
    MemoryError write_u64(std::uint64_t addr, std::uint64_t value) override {
        if (in_uart(addr)) return MemoryError::AccessFault;
        return ram_.write_u64(addr, value);
    }

private:
    static bool in_uart(std::uint64_t addr) noexcept {
        return addr >= uart_base && addr - uart_base < uart_extent;
    }

    Ram& ram_;
    wuwacp::Uart& uart_;
};

class SerialLog {
public:
    void push(std::uint8_t value) {
        if (bytes_.size() == log_capacity) {
            bytes_.pop_front();
            truncated_ = true;
        }
        bytes_.push_back(value);
    }

    void write_json(std::ostream& output) const {
        constexpr std::string_view digits = "0123456789abcdef";
        output << ",\"uart_hex\":\"";
        for (const auto byte : bytes_) {
            output << digits[byte >> 4U] << digits[byte & 0xfU];
        }
        output << "\",\"uart_truncated\":" << (truncated_ ? "true" : "false");
    }

private:
    std::deque<std::uint8_t> bytes_;
    bool truncated_ = false;
};

void hex_json(std::uint64_t value) {
    std::cout << "\"0x" << std::hex << value << std::dec << '"';
}

void emit(const wuwacp::Hart& hart, std::string_view status, unsigned retired,
          const std::optional<wuwacp::StepResult>& last, const SerialLog& serial,
          const wuwacp::Uart& uart) {
    std::cout << "{\"status\":\"" << status << "\",\"retired\":" << retired << ",\"pc\":";
    hex_json(hart.pc());
    std::cout << ",\"registers\":[";
    for (unsigned i = 0; i < 32; ++i) {
        if (i != 0) std::cout << ',';
        hex_json(hart.read_register(i));
    }
    std::cout << "],\"last\":";
    if (last) {
        std::cout << "{\"pc\":";
        hex_json(last->instruction_pc);
        std::cout << ",\"raw\":";
        hex_json(last->raw_instruction);
        std::cout << ",\"length\":" << static_cast<unsigned>(last->instruction_length)
                  << ",\"trap\":";
        if (last->trap) {
            std::cout << "{\"name\":\"" << wuwacp::exception_name(last->trap->cause)
                      << "\",\"value\":";
            hex_json(last->trap->tval);
            std::cout << '}';
        } else {
            std::cout << "null";
        }
        std::cout << '}';
    } else {
        std::cout << "null";
    }
    serial.write_json(std::cout);
    std::cout << ",\"uart_rx_pending\":" << uart.rx_pending() << "}\n" << std::flush;
}

std::optional<std::vector<std::uint8_t>> decode_rx(std::string_view hex) {
    if (hex.empty() || hex.size() % 2 != 0 || hex.size() > 2 * wuwacp::Uart::receive_capacity) {
        return std::nullopt;
    }
    std::vector<std::uint8_t> bytes;
    bytes.reserve(hex.size() / 2);
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        unsigned byte = 0;
        const auto* first = hex.data() + i;
        const auto parsed = std::from_chars(first, first + 2, byte, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != first + 2) return std::nullopt;
        bytes.push_back(static_cast<std::uint8_t>(byte));
    }
    return bytes;
}

std::optional<std::vector<std::uint8_t>> read_image(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return std::nullopt;
    const auto count = static_cast<std::streamoff>(file.tellg());
    if (count < 2 || count > static_cast<std::streamoff>(image_limit)) return std::nullopt;
    std::vector<std::uint8_t> image(static_cast<std::size_t>(count));
    if (!file.seekg(0).read(reinterpret_cast<char*>(image.data()), count)) return std::nullopt;
    return image;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: wuwacp_workbench IMAGE.bin\n";
        return 2;
    }
    const auto image = read_image(argv[1]);
    if (!image) {
        std::cerr << "Cannot read a flat image of 2 to " << image_limit << " bytes.\n";
        return 2;
    }

    Ram ram(std::vector<std::uint8_t>{});
    SerialLog serial;
    wuwacp::Uart uart([&serial](std::uint8_t byte) { serial.push(byte); });
    WorkbenchBus bus(ram, uart);
    wuwacp::Hart hart;
    std::optional<wuwacp::StepResult> last;
    const auto reset = [&] {
        ram = Ram(*image);
        hart.reset(origin);
        hart.write_register(2, origin + ram_size);
        last.reset();
        serial = SerialLog{};
        uart.reset();
    };
    reset();
    emit(hart, "ready", 0, last, serial, uart);
    for (std::string line; std::getline(std::cin, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "quit") break;
        if (line == "reset") {
            reset();
            emit(hart, "ready", 0, last, serial, uart);
            continue;
        }
        if (line.starts_with("rx ")) {
            const auto bytes = decode_rx(std::string_view(line).substr(3));
            if (!bytes) {
                std::cout << "{\"error\":\"rx expects 1 to 16 bytes as hex pairs\"}\n";
            } else if (!uart.enqueue_rx(*bytes)) {
                std::cout << "{\"error\":\"UART RX queue full; let the guest read first\"}\n";
            } else {
                std::cout << "{\"uart_rx_pending\":" << uart.rx_pending() << "}\n";
            }
            std::cout << std::flush;
            continue;
        }
        if (line.starts_with("memory ")) {
            std::string_view address(line);
            address.remove_prefix(7);
            if (address.starts_with("0x") || address.starts_with("0X")) address.remove_prefix(2);
            std::uint64_t addr = 0;
            const auto parsed = std::from_chars(address.data(), address.data() + address.size(), addr, 16);
            constexpr std::size_t view_width = 16;
            if (parsed.ec != std::errc{} || parsed.ptr != address.data() + address.size()
                || addr < origin || addr - origin > ram_size - view_width) {
                std::cout << "{\"error\":\"expected a RAM address with room for 16 bytes\"}\n" << std::flush;
                continue;
            }
            std::cout << "{\"address\":";
            hex_json(addr);
            std::cout << ",\"bytes\":[";
            for (std::size_t i = 0; i < view_width; ++i) {
                if (i != 0) std::cout << ',';
                hex_json(ram.read_u8(addr + i, AccessType::Load).value);
            }
            std::cout << "]}\n" << std::flush;
            continue;
        }
        unsigned count = 1;
        bool running = line.starts_with("run ");
        if (running) {
            const auto* end = line.data() + line.size();
            const auto parsed = std::from_chars(line.data() + 4, end, count);
            if (parsed.ec != std::errc{} || parsed.ptr != end || count == 0 || count > run_limit) {
                std::cout << "{\"error\":\"run count must be from 1 to 100000\"}\n" << std::flush;
                continue;
            }
        } else if (line != "step") {
            std::cout << "{\"error\":\"expected step, run N, reset, memory HEXADDR, rx HEX, or quit\"}\n" << std::flush;
            continue;
        }
        unsigned retired = 0;
        while (retired < count && (!last || last->retired())) {
            last = hart.step(bus);
            if (last->retired()) ++retired;
        }
        emit(hart, last && !last->retired() ? "trap" : (running ? "limit" : "stepped"), retired, last, serial, uart);
    }
}

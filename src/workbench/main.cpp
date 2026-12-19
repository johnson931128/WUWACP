#include "wuwacp/machine.hpp"

#include <array>
#include <utility>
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

constexpr std::size_t image_limit = wuwacp::Machine::ram_size - 64 * 1024;
constexpr unsigned run_limit = 100000;
constexpr std::size_t log_capacity = 4096;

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

void emit(const wuwacp::Machine& machine, std::string_view status, unsigned retired,
          const SerialLog& serial) {
    const auto& hart = machine.hart();
    const auto& last = machine.last_step();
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
    std::cout << ",\"uart_rx_pending\":" << machine.rx_pending() << "}\n" << std::flush;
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
    auto image = read_image(argv[1]);
    if (!image) {
        std::cerr << "Cannot read a flat image of 2 to " << image_limit << " bytes.\n";
        return 2;
    }

    SerialLog serial;
    wuwacp::Machine machine(std::move(*image), [&serial](std::uint8_t byte) { serial.push(byte); });
    emit(machine, "ready", 0, serial);
    for (std::string line; std::getline(std::cin, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "quit") break;
        if (line == "reset") {
            machine.reset();
            serial = SerialLog{};
            emit(machine, "ready", 0, serial);
            continue;
        }
        if (line.starts_with("rx ")) {
            const auto bytes = decode_rx(std::string_view(line).substr(3));
            if (!bytes) {
                std::cout << "{\"error\":\"rx expects 1 to 16 bytes as hex pairs\"}\n";
            } else if (!machine.enqueue_rx(*bytes)) {
                std::cout << "{\"error\":\"UART RX queue full; let the guest read first\"}\n";
            } else {
                std::cout << "{\"uart_rx_pending\":" << machine.rx_pending() << "}\n";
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
            std::array<std::uint8_t, 16> view{};
            if (parsed.ec != std::errc{} || parsed.ptr != address.data() + address.size()
                || !machine.read_ram(addr, view)) {
                std::cout << "{\"error\":\"expected a RAM address with room for 16 bytes\"}\n" << std::flush;
                continue;
            }
            std::cout << "{\"address\":";
            hex_json(addr);
            std::cout << ",\"bytes\":[";
            for (std::size_t i = 0; i < view.size(); ++i) {
                if (i != 0) std::cout << ',';
                hex_json(view[i]);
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
        const auto retired = machine.run(count);
        const auto& last = machine.last_step();
        emit(machine, last && !last->retired() ? "trap" : (running ? "limit" : "stepped"), retired, serial);
    }
}

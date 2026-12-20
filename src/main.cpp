#include "wuwacp/elf_loader.hpp"
#include "wuwacp/machine.hpp"

#include <charconv>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {

constexpr std::streamoff file_limit = 16 * 1024 * 1024;

wuwacp::ElfImage read_program(const char* path, bool direct) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) throw std::runtime_error("Cannot open ELF file");
    const auto size = static_cast<std::streamoff>(file.tellg());
    if (size <= 0 || size > file_limit) throw std::runtime_error("Expected ELF file up to 16 MiB");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (!file.seekg(0).read(reinterpret_cast<char*>(bytes.data()), size)) {
        throw std::runtime_error("Cannot read ELF file");
    }
    return wuwacp::load_elf(bytes, direct);
}

int run(int argc, char** argv) {
    const bool direct = argc > 1 && std::string_view(argv[1]) == "--direct";
    if (direct) { ++argv; --argc; }
    unsigned budget = direct ? 100000000 : 1000000;
    std::string_view input;
    if (argc < 2 || argc % 2 != 0) {
        throw std::invalid_argument("Usage: wuwacp [--direct] PROGRAM.elf [--max-steps N] [--rx TEXT]");
    }
    for (int i = 2; i < argc; i += 2) {
        const std::string_view option(argv[i]);
        const std::string_view value(argv[i + 1]);
        if (option == "--max-steps") {
            const auto end = value.data() + value.size();
            const auto parsed = std::from_chars(value.data(), end, budget);
            if (parsed.ec != std::errc{} || parsed.ptr != end || !budget) {
                throw std::invalid_argument("Invalid instruction budget");
            }
        } else if (option == "--rx") {
            input = value;
        } else {
            throw std::invalid_argument("Unknown option");
        }
    }

    auto program = read_program(argv[1], direct);
#ifdef _WIN32
    // Preserve guest bytes even when stdout is redirected.
    if (_setmode(_fileno(stdout), _O_BINARY) == -1) throw std::runtime_error("Cannot set binary stdout");
#endif
    wuwacp::Machine machine(std::move(program.ram), [](std::uint8_t byte) {
        std::cout.put(static_cast<char>(byte));
    }, program.entry, direct);
    if (!machine.enqueue_rx({reinterpret_cast<const std::uint8_t*>(input.data()), input.size()})) {
        throw std::invalid_argument("UART input exceeds FIFO capacity");
    }

    const auto retired = machine.run(budget);
    if (!std::cout.flush()) throw std::runtime_error("UART output failed");
    const auto& last = machine.last_step();
    if (direct) std::cerr << "timer_wakes=" << machine.timer_wakeups() << " timer_irqs=" << machine.timer_interrupts() << " ";
    std::cerr << "retired=" << retired << " pc=0x" << std::hex << machine.hart().pc();
    if (!direct && last && last->trap) {
        const auto& trap = *last->trap;
        std::cerr << " trap=" << wuwacp::exception_name(trap.cause) << " tval=0x" << trap.tval << '\n';
        return trap.cause == wuwacp::ExceptionCode::Breakpoint ? 0 : 1;
    }
    std::cerr << " instruction limit reached\n";
    return 3;
}

} // namespace

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << "wuwacp: " << error.what() << '\n';
        return 2;
    }
}

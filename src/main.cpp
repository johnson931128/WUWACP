#include "wuwacp/elf_loader.hpp"
#include "wuwacp/machine.hpp"
#include "wuwacp/memory/rom.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <conio.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <poll.h>
#include <unistd.h>
#include <termios.h>
#endif

namespace {

constexpr std::streamoff file_limit = 16 * 1024 * 1024;

std::vector<std::uint8_t> read_file(const char *path, std::streamoff limit) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
        throw std::runtime_error("Cannot open image");
    const auto size = static_cast<std::streamoff>(file.tellg());
    if (size <= 0 || size > limit)
        throw std::runtime_error("Image empty or exceeds size limit");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (!file.seekg(0).read(reinterpret_cast<char *>(bytes.data()), size)) {
        throw std::runtime_error("Cannot read image");
    }
    return bytes;
}

// Poll host input between bounded execution batches. No host thread touches the hart.
class Console {
#ifndef _WIN32
    termios saved_{};
    bool changed_ = false;
#endif
  public:
    explicit Console(bool enabled) {
#ifndef _WIN32
        if (enabled && isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &saved_) == 0) {
            auto raw = saved_;
            raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
            raw.c_cc[VMIN] = 1;
            raw.c_cc[VTIME] = 0;
            changed_ = tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0;
        }
#else
        (void)enabled;
#endif
    }
    ~Console() {
#ifndef _WIN32
        if (changed_)
            tcsetattr(STDIN_FILENO, TCSANOW, &saved_);
#endif
    }
    int poll_byte() {
#ifdef _WIN32
        if (_isatty(_fileno(stdin)))
            return _kbhit() ? _getch() : -1;
        HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
        DWORD n = 0;
        if (GetFileType(in) == FILE_TYPE_PIPE) {
            if (!PeekNamedPipe(in, nullptr, 0, nullptr, &n, nullptr))
                return 29;
            if (!n)
                return -1;
        }
        unsigned char ch;
        return ReadFile(in, &ch, 1, &n, nullptr) && n ? ch : 29;
#else
        pollfd descriptor{STDIN_FILENO, POLLIN, 0};
        if (poll(&descriptor, 1, 0) <= 0)
            return -1;
        unsigned char ch;
        return ::read(STDIN_FILENO, &ch, 1) == 1 ? ch : 29;
#endif
    }
};

int run(int argc, char **argv) {
    const bool direct = argc > 1 && std::string_view(argv[1]) == "--direct";
    const bool firmware = argc > 1 && std::string_view(argv[1]) == "--firmware";
    const bool system = direct || firmware;
    if (system) {
        ++argv;
        --argc;
    }
    const bool interactive = system && argc > 1 && std::string_view(argv[1]) == "--console";
    if (interactive) {
        ++argv;
        --argc;
    }
    bool unlimited = interactive;
    unsigned budget = firmware ? 200000000 : direct ? 100000000 : 1000000;
    std::string_view input;
    std::string disk;
    const char *flash = nullptr;
    if (argc < 2 || argc % 2 != 0) {
        throw std::invalid_argument(
            "Usage: wuwacp [--direct [--console]] PROGRAM.elf [--disk IMAGE] or wuwacp --firmware "
            "[--console] FW_DYNAMIC.bin --flash IMAGE --disk IMAGE "
            "[--max-steps N] [--rx TEXT]");
    }
    for (int i = 2; i < argc; i += 2) {
        const std::string_view option(argv[i]);
        const std::string_view value(argv[i + 1]);
        if (option == "--max-steps") {
            unlimited = false;
            const auto end = value.data() + value.size();
            const auto parsed = std::from_chars(value.data(), end, budget);
            if (parsed.ec != std::errc{} || parsed.ptr != end || !budget) {
                throw std::invalid_argument("Invalid instruction budget");
            }
        } else if (firmware && option == "--flash") {
            flash = argv[i + 1];
        } else if (system && option == "--disk") {
            disk = value;
        } else if (option == "--rx") {
            input = value;
        } else {
            throw std::invalid_argument("Unknown option");
        }
    }

    if (firmware && (!flash || disk.empty()))
        throw std::invalid_argument("Expected --flash IMAGE and --disk IMAGE");
    if (firmware &&
        (std::filesystem::equivalent(disk, flash) || std::filesystem::equivalent(disk, argv[1])))
        throw std::invalid_argument("Writable disk must be distinct from firmware and flash");
    const auto mode = firmware ? wuwacp::BootMode::Firmware
                      : direct ? wuwacp::BootMode::Direct
                               : wuwacp::BootMode::Bare;
    auto program = firmware
                       ? wuwacp::ElfImage{read_file(argv[1], 2 * 1024 * 1024), wuwacp::Machine::ram_base}
                       : wuwacp::load_elf(read_file(argv[1], file_limit), direct);
#ifdef _WIN32
    // Preserve guest bytes even when stdout is redirected.
    if (_setmode(_fileno(stdout), _O_BINARY) == -1)
        throw std::runtime_error("Cannot set binary stdout");
#endif
    wuwacp::Machine machine(
        std::move(program.ram), [](std::uint8_t byte) { std::cout.put(static_cast<char>(byte)); },
        program.entry, mode, disk,
        flash ? read_file(flash, wuwacp::Rom::flash_size) : std::vector<std::uint8_t>{});
    if (!system &&
        !machine.enqueue_rx({reinterpret_cast<const std::uint8_t *>(input.data()), input.size()})) {
        throw std::invalid_argument("UART input exceeds FIFO capacity");
    }

    std::uint64_t retired = 0;
    Console console(interactive);
    // Let the firmware finish its 16550 FIFO reset before preloading scripted input.
    bool rx_ready = !firmware;
    while (unlimited || budget) {
        if (interactive && input.empty()) {
            std::cout.flush();
            while (machine.rx_pending() < wuwacp::Uart::receive_capacity) {
                int ch = console.poll_byte();
                if (ch == 29)
                    return 0;
                if (ch < 0)
                    break;
                const auto byte = static_cast<std::uint8_t>(ch);
                if (!machine.enqueue_rx({&byte, 1}))
                    throw std::logic_error("Unexpected full FIFO");
            }
        }
        if (!rx_ready && machine.hart().csrs().mode != wuwacp::Mode::Machine) rx_ready=true;
        if (system && !input.empty() && rx_ready) {
            auto n = std::min(input.size(), wuwacp::Uart::receive_capacity - machine.rx_pending());
            if (machine.enqueue_rx({reinterpret_cast<const std::uint8_t *>(input.data()), n}))
                input.remove_prefix(n);
        }
        auto count = unlimited ? 4096u : system ? std::min(4096u, budget) : budget;
        retired += machine.run(count);
        if (!unlimited)
            budget -= count;
    }
    if (!std::cout.flush())
        throw std::runtime_error("UART output failed");
    const auto &last = machine.last_step();
    if (firmware)
        std::cerr << "machine_timer_irqs=" << machine.machine_timer_interrupts() << " ";
    if (system)
        std::cerr << "timer_wakes=" << machine.timer_wakeups()
                  << " timer_irqs=" << machine.timer_interrupts() << " ";
    std::cerr << "retired=" << retired << " pc=0x" << std::hex << machine.hart().pc();
    if (!system && last && last->trap) {
        const auto &trap = *last->trap;
        std::cerr << " trap=" << wuwacp::exception_name(trap.cause) << " tval=0x" << trap.tval << '\n';
        return trap.cause == wuwacp::ExceptionCode::Breakpoint ? 0 : 1;
    }
    std::cerr << " instruction limit reached\n";
    return 3;
}

} // namespace

int main(int argc, char **argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception &error) {
        std::cerr << "wuwacp: " << error.what() << '\n';
        return 2;
    }
}

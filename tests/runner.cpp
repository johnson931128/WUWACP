#include <charconv>
#include <chrono>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string_view>

// Linked to exactly one hardware exercise. Return zero or a failing checkpoint.
int exercise(std::uint64_t &retired);

int main(int argc, char **argv) {
    unsigned repeat = 1;
    if (argc == 2) {
        const std::string_view arg(argv[1]);
        const auto end = arg.data() + arg.size();
        const auto result = std::from_chars(arg.data(), end, repeat);
        if (result.ptr != end || result.ec != std::errc{} || !repeat)
            return 2;
    } else if (argc != 1)
        return 2;
    using Clock = std::chrono::steady_clock;
    std::uint64_t total = 0;
    int failure = 0;
    unsigned runs = 0;
    const auto start = Clock::now();
    while (runs < repeat && !failure) {
        ++runs;
        std::uint64_t retired = 0;
        try {
            failure = exercise(retired);
        } catch (const std::exception &e) {
            std::cerr << e.what() << '\n';
            failure = -1;
        }
        total += retired;
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
    std::cout << DEVICE << " " << (failure ? "FAIL" : "PASS") << " runs=" << runs
              << " elapsed_ns=" << elapsed.count() << " guest_retired=" << total;
    if (failure)
        std::cout << " checkpoint=" << failure;
    std::cout << '\n';
    return failure ? 1 : 0;
}

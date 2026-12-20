#include "wuwacp/devices/uart.hpp"
using namespace wuwacp;
int exercise(std::uint64_t &) {
    unsigned count = 0;
    Uart u([&](std::uint8_t c) {
        if (c == 42)
            ++count;
    });
    if (!u.write(1, 1) || u.interrupt())
        return 1;
    for (unsigned i = 0; i < 4096; ++i) {
        if (!u.enqueue_rx(std::array<std::uint8_t, 1>{42}) || !u.interrupt() || u.read(5) != 0x61)
            return 2;
        if (u.read(0) != 42 || u.interrupt() || !u.write(0, 42))
            return 3;
    }
    return count == 4096 ? 0 : 4;
}

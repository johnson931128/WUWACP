#include "wuwacp/devices/virtio_block.hpp"
#include "wuwacp/machine.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
using namespace wuwacp;
namespace fs = std::filesystem;
struct Fixture {
    fs::path directory =
        fs::temp_directory_path() / ("wuwacp-check-" + std::to_string(std::random_device{}()));
    fs::path path = directory / "disk.img";
    Fixture() {
        if (!fs::create_directory(directory))
            throw std::runtime_error("Temporary directory unavailable");
        std::ofstream(path, std::ios::binary).write(std::string(512, 0).data(), 512);
    }
    ~Fixture() {
        std::error_code ec;
        fs::remove(path, ec);
        fs::remove(directory, ec);
    }
};
int main() {
    Fixture fixture;
    Ram ram(4096);
    VirtioBlock b(ram, fixture.path.string());
    constexpr unsigned base = Machine::ram_base;
    b.write(0x70, 3);
    b.write(0x70, 11);
    if (b.read(0x70) & 8)
        return 1;
    b.write(0x20, 512);
    b.write(0x24, 1);
    b.write(0x20, 1);
    b.write(0x70, 11);
    b.write(0x38, 8);
    b.write(0x80, base);
    b.write(0x90, base + 256);
    b.write(0xa0, base + 512);
    b.write(0x44, 1);
    b.write(0x70, 15);
    auto descriptor = [&](unsigned i, std::uint64_t addr, unsigned len, unsigned flags) {
        ram.write_u64(16 * i, addr);
        ram.write_u32(16 * i + 8, len);
        ram.write_u16(16 * i + 12, flags);
        ram.write_u16(16 * i + 14, i + 1);
    };
    auto submit = [&](unsigned index, unsigned op) {
        ram.write_u32(1024, op);
        ram.write_u8(3072, 255);
        ram.write_u16(258, index);
        b.write(0x64, 1);
        b.write(0x50, 0);
        return b.interrupt() && ram.read_u16(514, AccessType::Load).value == index &&
               ram.read_u8(3072, AccessType::Load).value == 0;
    };
    descriptor(0, base + 1024, 16, 1);
    descriptor(1, base + 2048, 512, 1);
    descriptor(2, base + 3072, 1, 2);
    ram.write_u8(2048, 99);
    if (!submit(1, 1))
        return 2;
    descriptor(1, base + 3072, 1, 2);
    if (!submit(2, 4) || std::ifstream(fixture.path, std::ios::binary).get() != 99)
        return 3;
    ram.write_u8(2048, 0);
    descriptor(1, base + 2048, 512, 3);
    if (!submit(3, 0) || ram.read_u8(2048, AccessType::Load).value != 99)
        return 4;
    ram.write_u64(1032, UINT64_MAX);
    if (submit(4, 0) || ram.read_u8(3072, AccessType::Load).value != 1)
        return 5;
    descriptor(1, UINT64_MAX, 512, 3);
    if (submit(5, 0) || !(b.read(0x70) & 64))
        return 6;
    b.write(0x70, 0);
    if (b.interrupt() || b.read(0x44) || b.read(0x70))
        return 7;
    std::cout << "VirtIO block PASS";
}
#include "wuwacp/devices/virtio_block.hpp"
#include "wuwacp/machine.hpp"
#include <array>
#include <filesystem>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
#include <stdexcept>
namespace wuwacp {
namespace {
// VirtIO 1.2 sections 2.7, 4.2 and 5.2. One split queue, no indirect descriptors.
constexpr unsigned queue_max = 128, sector_size = 512, flush_feature = 1u << 9;
constexpr unsigned features_ok = 8, driver_ok = 4, needs_reset = 64;
constexpr unsigned read_op = 0, write_op = 1, flush_op = 4;
constexpr unsigned next = 1, writable = 2;
using Bytes = std::span<std::uint8_t>;
std::uint64_t get(Bytes b, unsigned offset, unsigned width) {
    std::uint64_t value = 0;
    for (unsigned i = 0; i < width; ++i)
        value |= std::uint64_t{b[offset + i]} << (8 * i);
    return value;
}
void put(Bytes b, unsigned offset, unsigned width, unsigned value) {
    for (unsigned i = 0; i < width; ++i)
        b[offset + i] = static_cast<std::uint8_t>(value >> (8 * i));
}
} // namespace
VirtioBlock::VirtioBlock(Ram &ram, const std::string &path) : ram_(ram) {
    if (!std::filesystem::is_regular_file(path))
        throw std::runtime_error("Expected a regular disk file");
    const auto size = std::filesystem::file_size(path);
    disk_.reset(std::fopen(path.c_str(), "r+b"));
    if (!disk_ || size == 0 || size > INT64_MAX || size % sector_size)
        throw std::runtime_error("Disk must be a writable raw image of whole sectors");
    sectors_ = size / sector_size;
}
void VirtioBlock::reset() { q_ = {}; }
Bytes VirtioBlock::dma(std::uint64_t address, std::size_t size) {
    if (address < Machine::ram_base)
        return {};
    return ram_.dma(address - Machine::ram_base, size);
}
std::uint32_t VirtioBlock::read(std::uint32_t a) {
    switch (a) {
    case 0:
        return 0x74726976;
    case 4:
        return 2;
    case 8:
        return 2;
    case 12:
        return 0x41575557;
    case 0x10:
        return q_.device_sel == 1 ? 1 : q_.device_sel == 0 ? flush_feature : 0;
    case 0x34:
        return q_.selected ? 0 : queue_max;
    case 0x44:
        return q_.selected ? 0 : q_.ready;
    case 0x60:
        return q_.irq;
    case 0x70:
        return q_.status;
    case 0x100:
        return static_cast<unsigned>(sectors_);
    case 0x104:
        return static_cast<unsigned>(sectors_ >> 32);
    default:
        return 0;
    }
}
void VirtioBlock::write(std::uint32_t a, std::uint32_t v) {
    switch (a) {
    case 0x14:
        q_.device_sel = v;
        return;
    case 0x24:
        q_.driver_sel = v;
        return;
    case 0x20:
        if (!(q_.status & features_ok)) {
            if (q_.driver_sel == 0)
                q_.low = v;
            if (q_.driver_sel == 1)
                q_.high = v;
        }
        return;
    case 0x30:
        q_.selected = v;
        return;
    case 0x64:
        q_.irq &= ~v;
        return;
    case 0x70:
        if (!v) {
            reset();
            return;
        }
        q_.status |= v & 0x8f;
        if (q_.high != 1 || (q_.low & ~flush_feature) || (q_.status & 3) != 3)
            q_.status &= ~features_ok;
        if (!(q_.status & features_ok))
            q_.status &= ~driver_ok;
        return;
    case 0x50:
        if (!v && q_.ready && (q_.status & 0xcf) == 15 && !notify()) {
            q_.status |= needs_reset;
            q_.irq |= 2;
        }
        return;
    }
    if (q_.selected)
        return;
    if (a == 0x44) {
        q_.ready = v == 1 && q_.num && q_.num <= queue_max && !(q_.num & (q_.num - 1));
        return;
    }
    if (q_.ready)
        return;
    if (a == 0x38)
        q_.num = v;
    auto address = [&](unsigned offset, std::uint64_t &field) {
        if (a == offset)
            field = (field & 0xffffffff00000000ULL) | v;
        if (a == offset + 4)
            field = (field & 0xffffffffULL) | (std::uint64_t{v} << 32);
    };
    address(0x80, q_.desc);
    address(0x90, q_.avail);
    address(0xa0, q_.used);
}

bool VirtioBlock::notify() {
    const auto n = q_.num;
    if (q_.desc % 16 || q_.avail % 2 || q_.used % 4)
        return false;
    auto table = dma(q_.desc, 16 * n), available = dma(q_.avail, 4 + 2 * n),
         used = dma(q_.used, 4 + 8 * n);
    if (table.empty() || available.empty() || used.empty())
        return false;
    const auto end = static_cast<std::uint16_t>(get(available, 2, 2));
    if (static_cast<std::uint16_t>(end - q_.cursor) > n)
        return false;
    while (q_.cursor != end) {
        const auto slot = q_.cursor % n;
        const auto head = static_cast<unsigned>(get(available, 4 + 2 * slot, 2));
        const auto length = request(table, head);
        if (!length)
            return false;
        put(used, 4 + 8 * slot, 4, head);
        put(used, 8 + 8 * slot, 4, length);
        ++q_.cursor;
        put(used, 2, 2, q_.cursor);
        if (!(get(available, 0, 2) & 1))
            q_.irq |= 1;
    }
    return true;
}

unsigned VirtioBlock::request(Bytes table, unsigned head) {
    struct Segment {
        Bytes data;
        bool write;
    };
    std::array<Segment, queue_max> chain;
    unsigned count = 0;
    // Validate the whole chain before touching the backing file.
    while (true) {
        if (head >= q_.num || count >= q_.num)
            return 0;
        auto d = table.subspan(16 * head, 16);
        auto data = dma(get(d, 0, 8), get(d, 8, 4));
        const auto flags = get(d, 12, 2);
        if (data.empty() || (flags & ~3ULL))
            return 0;
        chain[count++] = {data, (flags & writable) != 0};
        if (!(flags & next))
            break;
        head = static_cast<unsigned>(get(d, 14, 2));
    }
    if (count < 2 || chain[0].write || chain[0].data.size() != 16 || !chain[count - 1].write ||
        chain[count - 1].data.size() != 1)
        return 0;
    auto &status = chain[count - 1].data[0];
    const auto type = get(chain[0].data, 0, 4), sector = get(chain[0].data, 8, 8);
    if (type == flush_op && (q_.low & flush_feature) && count == 2) {
        auto *f = disk_.get();
#ifdef _WIN32
        status = std::fflush(f) == 0 && _commit(_fileno(f)) == 0 ? 0 : 1;
#else
        status = std::fflush(f) == 0 && fsync(fileno(f)) == 0 ? 0 : 1;
#endif
        return 1;
    }
    if (type != read_op && type != write_op) {
        status = 2;
        return 1;
    }
    std::uint64_t total = 0;
    for (unsigned i = 1; i + 1 < count; ++i) {
        if (chain[i].write != (type == read_op))
            return 0;
        total += chain[i].data.size();
    }
    if (!total || total > Machine::direct_size || total % sector_size || sector >= sectors_ ||
        total / sector_size > sectors_ - sector) {
        status = 1;
        return 1;
    }
    auto *f = disk_.get();
    std::clearerr(f);
    const auto offset = static_cast<std::int64_t>(sector * sector_size);
#ifdef _WIN32
    bool ok = _fseeki64(f, offset, SEEK_SET) == 0;
#else
    bool ok = fseeko(f, offset, SEEK_SET) == 0;
#endif
    for (unsigned i = 1; i + 1 < count && ok; ++i) {
        auto data = chain[i].data;
        auto bytes = type == read_op ? std::fread(data.data(), 1, data.size(), f)
                                     : std::fwrite(data.data(), 1, data.size(), f);
        ok = bytes == data.size();
    }
    status = ok ? 0 : 1;
    return 1 + (type == read_op && ok ? static_cast<unsigned>(total) : 0);
}
} // namespace wuwacp

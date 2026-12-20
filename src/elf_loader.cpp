#include "wuwacp/elf_loader.hpp"
#include "wuwacp/machine.hpp"

#include <algorithm>
#include <bit>
#include <stdexcept>

namespace wuwacp {
namespace {

// ELF gABI: Elf64_Ehdr and Elf64_Phdr field offsets. Read only checked spans.
using Bytes = std::span<const std::uint8_t>;
constexpr std::size_t header_size = 64;
constexpr std::size_t ph_size = 56;
constexpr unsigned et_exec = 2, em_riscv = 243;
constexpr unsigned pt_load = 1, pt_dynamic = 2, pt_interp = 3, pf_x = 1;

std::uint64_t field(Bytes bytes, std::size_t offset, unsigned width = 8) {
    std::uint64_t value = 0;
    for (unsigned i = 0; i < width; ++i) {
        value |= std::uint64_t{bytes[offset + i]} << (8 * i);
    }
    return value;
}

bool fits(std::uint64_t offset, std::uint64_t size, std::size_t limit) {
    return offset <= limit && size <= limit - offset;
}

void validate_header(Bytes file) {
    if (file.size() < header_size || field(file, 0, 4) != 0x464c457f ||
        file[4] != 2 || file[5] != 1 || file[6] != 1 || field(file, 20, 4) != 1 ||
        field(file, 16, 2) != et_exec || field(file, 18, 2) != em_riscv ||
        field(file, 52, 2) != header_size || field(file, 54, 2) != ph_size) {
        throw std::invalid_argument("Expected a little-endian RV64 ELF executable");
    }
    const auto count = field(file, 56, 2);
    const auto offset = field(file, 32);
    if (!count || count == 0xffff || offset < header_size ||
        !fits(offset, count * ph_size, file.size())) {
        throw std::invalid_argument("Invalid ELF program header table");
    }
}

} // namespace

ElfImage load_elf(Bytes file, bool direct) {
    validate_header(file);
    ElfImage image{std::vector<std::uint8_t>(direct ? Machine::dtb_offset : Machine::ram_size, 0), field(file, 24)};
    const auto table = field(file, 32);
    const auto count = field(file, 56, 2);
    bool executable_entry = false;
    std::uint64_t previous_end = Machine::ram_base;

    for (std::size_t i = 0; i < count; ++i) {
        const auto ph = file.subspan(table + i * ph_size, ph_size);
        const auto type = field(ph, 0, 4);
        if (type == pt_interp || type == pt_dynamic) {
            throw std::invalid_argument("Dynamic ELF loading is unsupported");
        }
        if (type != pt_load) continue;

        const auto flags = field(ph, 4, 4);
        const auto offset = field(ph, 8);
        const auto address = field(ph, 16);
        const auto physical = field(ph, 24);
        const auto filesz = field(ph, 32);
        const auto memsz = field(ph, 40);
        const auto align = field(ph, 48);
        if (filesz > memsz || !fits(offset, filesz, file.size())) {
            throw std::invalid_argument("Invalid PT_LOAD file range");
        }
        if (align > 1 && (!std::has_single_bit(align) || offset % align != address % align)) {
            throw std::invalid_argument("Invalid PT_LOAD alignment");
        }
        if (memsz == 0) continue;
        if (physical != address || address < Machine::ram_base ||
            !fits(address - Machine::ram_base, memsz, image.ram.size())) {
            throw std::invalid_argument("PT_LOAD requires identity-mapped RAM");
        }
        // The gABI orders PT_LOAD by virtual address. Disallow shared bytes.
        if (address < previous_end) {
            throw std::invalid_argument("Overlapping or unordered PT_LOAD segments");
        }
        previous_end = address + memsz;
        // The untouched tail (including BSS) stays zero in the fresh RAM image.
        std::copy_n(file.data() + offset, filesz, image.ram.data() + (address - Machine::ram_base));
        if ((flags & pf_x) && image.entry >= address && fits(image.entry - address, 2, filesz)) {
            executable_entry = true;
        }
    }
    if (!executable_entry || image.entry % 2 != 0) {
        throw std::invalid_argument("Entry must be aligned and inside executable file data");
    }
    return image;
}

} // namespace wuwacp

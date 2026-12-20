#include "wuwacp/memory/ram.hpp"
namespace wuwacp {
MemoryResult<std::uint8_t> Ram::read_u8(std::uint64_t a, AccessType) { return read<std::uint8_t>(a); }
MemoryResult<std::uint16_t> Ram::read_u16(std::uint64_t a, AccessType) { return read<std::uint16_t>(a); }
MemoryResult<std::uint32_t> Ram::read_u32(std::uint64_t a, AccessType) { return read<std::uint32_t>(a); }
MemoryResult<std::uint64_t> Ram::read_u64(std::uint64_t a, AccessType) { return read<std::uint64_t>(a); }
MemoryError Ram::write_u8(std::uint64_t a, std::uint8_t v) { return write(a, v); }
MemoryError Ram::write_u16(std::uint64_t a, std::uint16_t v) { return write(a, v); }
MemoryError Ram::write_u32(std::uint64_t a, std::uint32_t v) { return write(a, v); }
MemoryError Ram::write_u64(std::uint64_t a, std::uint64_t v) { return write(a, v); }
} // namespace wuwacp

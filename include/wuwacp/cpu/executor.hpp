#pragma once

#include "wuwacp/cpu/decoder.hpp"
#include "wuwacp/cpu/exception.hpp"
#include "wuwacp/memory/memory_interface.hpp"

#include <optional>

namespace wuwacp {

class Hart;

// Executes a single decoded instruction against hart state and guest memory.
// Returns std::nullopt on retirement (with hart PC and architectural state
// updated), or TrapInfo on exception (leaving hart PC and destination register
// unmodified).
[[nodiscard]] std::optional<TrapInfo> execute_instruction(
    Hart& hart,
    MemoryInterface& memory,
    const DecodedInstruction& inst
);

} // namespace wuwacp

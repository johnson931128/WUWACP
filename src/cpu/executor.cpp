#include "wuwacp/cpu/executor.hpp"

#include "wuwacp/cpu/hart.hpp"

namespace wuwacp {

std::optional<TrapInfo> execute_instruction(
    Hart& /*hart*/,
    MemoryInterface& /*memory*/,
    const DecodedInstruction& inst
) {
    // Stage 2 placeholder: RV64I execution is implemented in Stage 3.
    return TrapInfo{ExceptionCode::IllegalInstruction, inst.raw};
}

} // namespace wuwacp

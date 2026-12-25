#pragma once
#include "wuwacp/cpu/hart.hpp"
namespace wuwacp {
void direct_sbi(Hart& hart, std::uint64_t& deadline);
}

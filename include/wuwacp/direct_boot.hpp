#pragma once
#include "wuwacp/cpu/hart.hpp"
#include <vector>
namespace wuwacp {
std::vector<std::uint8_t> device_tree(bool disk);
void direct_sbi(Hart& hart, std::uint64_t& deadline);
}

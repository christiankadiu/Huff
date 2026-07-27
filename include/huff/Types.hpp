#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace huff {

using FrequencyTable = std::array<std::uint64_t, 256>;
using HuffmanCode = std::vector<bool>;
using CodeTable = std::array<HuffmanCode, 256>;

}

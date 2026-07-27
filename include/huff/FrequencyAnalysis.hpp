#pragma once

#include "huff/Types.hpp"

#include <cstdint>
#include <filesystem>

namespace huff {

struct FrequencyAnalysis {
    FrequencyTable frequencies{};
    std::uint64_t originalSize = 0;
    std::uint16_t uniqueSymbols = 0;
};

FrequencyAnalysis analyzeFrequencies(const std::filesystem::path& inputPath);

}

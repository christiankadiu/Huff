#pragma once

#include "huff/Statistics.hpp"

#include <filesystem>

namespace huff {

constexpr std::uint64_t kDefaultMaxOutputBytes = 256ULL * 1024 * 1024;

class Decompressor {
public:
    DecompressionStatistics decompress(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath,
                                       std::uint64_t maxOutputBytes = kDefaultMaxOutputBytes);
};

}

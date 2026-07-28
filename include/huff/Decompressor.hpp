#pragma once

#include "huff/Statistics.hpp"

#include <filesystem>

namespace huff {

class Decompressor {
public:
    DecompressionStatistics decompress(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath);
};

}

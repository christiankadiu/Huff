#pragma once

#include "huff/Statistics.hpp"

#include <filesystem>

namespace huff {

class Compressor {
public:
    CompressionStatistics compress(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath);
};

}

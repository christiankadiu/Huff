#pragma once

#include <cstdint>

namespace huff {

struct CompressionStatistics {
    std::uint64_t originalSize = 0;
    std::uint64_t compressedSize = 0;
    double compressionRatio = 0.0;
    double spaceSavingPercentage = 0.0;
};

struct DecompressionStatistics {
    std::uint64_t compressedSize = 0;
    std::uint64_t decompressedSize = 0;
};

}

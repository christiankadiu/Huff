#include "huff/FrequencyAnalysis.hpp"

#include <array>
#include <cstddef>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace huff {

FrequencyAnalysis analyzeFrequencies(const std::filesystem::path& inputPath)
{
    std::ifstream input(inputPath, std::ios::binary);
    if (!input) {
        throw std::runtime_error("unable to open input file");
    }

    FrequencyAnalysis analysis;
    std::array<char, 64 * 1024> buffer{};

    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize bytesRead = input.gcount();

        if (bytesRead <= 0) {
            continue;
        }

        if (analysis.originalSize > std::numeric_limits<std::uint64_t>::max() - static_cast<std::uint64_t>(bytesRead)) {
            throw std::overflow_error("input file is too large");
        }

        analysis.originalSize += static_cast<std::uint64_t>(bytesRead);

        for (std::streamsize index = 0; index < bytesRead; ++index) {
            const auto symbol = static_cast<unsigned char>(buffer[static_cast<std::size_t>(index)]);
            ++analysis.frequencies[symbol];
        }
    }

    if (input.bad()) {
        throw std::runtime_error("error while reading input file");
    }

    for (const std::uint64_t frequency : analysis.frequencies) {
        if (frequency > 0) {
            ++analysis.uniqueSymbols;
        }
    }

    return analysis;
}

}

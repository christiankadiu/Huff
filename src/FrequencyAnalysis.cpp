#include "huff/FrequencyAnalysis.hpp"

#include "huff/CheckedMath.hpp"
#include "huff/Error.hpp"
#include "huff/PathUtils.hpp"

#include <array>
#include <cstddef>
#include <fstream>

namespace huff {

FrequencyAnalysis analyzeFrequencies(const std::filesystem::path& inputPath)
{
    std::ifstream input(inputPath, std::ios::binary);
    if (!input) {
        throw HuffError(kExitCannotOpenFile, "unable to open input file: " + pathText(inputPath));
    }

    return analyzeFrequencies(input);
}

FrequencyAnalysis analyzeFrequencies(std::istream& input)
{
    FrequencyAnalysis analysis;
    std::array<char, 64 * 1024> buffer{};

    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize bytesRead = input.gcount();

        if (bytesRead <= 0) {
            continue;
        }

        analysis.originalSize = checkedAdd(analysis.originalSize, static_cast<std::uint64_t>(bytesRead));

        for (std::streamsize index = 0; index < bytesRead; ++index) {
            const auto symbol = static_cast<unsigned char>(buffer[static_cast<std::size_t>(index)]);
            ++analysis.frequencies[symbol];
        }
    }

    if (input.bad()) {
        throw HuffError(kExitIoError, "error while reading input file");
    }

    for (const std::uint64_t frequency : analysis.frequencies) {
        if (frequency > 0) {
            ++analysis.uniqueSymbols;
        }
    }

    return analysis;
}

}

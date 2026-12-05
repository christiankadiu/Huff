#include "huff/Compressor.hpp"

#include "huff/BitWriter.hpp"
#include "huff/Error.hpp"
#include "huff/FileFormat.hpp"
#include "huff/FrequencyAnalysis.hpp"
#include "huff/HuffmanTree.hpp"
#include "huff/PathUtils.hpp"
#include "huff/PendingOutput.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <stdexcept>
#include <string>

namespace huff {
namespace {

std::uint8_t encodeInputFile(std::istream& input, std::ostream& output, const CodeTable& codes, FrequencyTable remaining)
{
    BitWriter writer(output);
    std::array<char, 64 * 1024> buffer{};

    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize bytesRead = input.gcount();

        for (std::streamsize index = 0; index < bytesRead; ++index) {
            const auto symbol = static_cast<unsigned char>(buffer[static_cast<std::size_t>(index)]);
            if (remaining[symbol] == 0) {
                throw HuffError(kExitIoError, "input changed during compression");
            }
            --remaining[symbol];
            writer.writeBits(codes[symbol]);
        }
    }

    if (input.bad()) {
        throw HuffError(kExitIoError, "error while reading input file");
    }

    if (std::any_of(remaining.begin(), remaining.end(), [](auto count) { return count != 0; })) {
        throw HuffError(kExitIoError, "input changed during compression");
    }
    return writer.flush();
}

CompressionStatistics makeStatistics(std::uint64_t originalSize, std::uint64_t compressedSize)
{
    CompressionStatistics statistics;
    statistics.originalSize = originalSize;
    statistics.compressedSize = compressedSize;

    if (originalSize > 0) {
        statistics.compressionRatio = static_cast<double>(compressedSize) / static_cast<double>(originalSize);
        statistics.spaceSavingPercentage = (1.0 - statistics.compressionRatio) * 100.0;
    }

    return statistics;
}

}

CompressionStatistics Compressor::compress(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath)
{
    validateInputOutputPaths(inputPath, outputPath);

    std::ifstream input(inputPath, std::ios::binary);
    if (!input) {
        throw HuffError(kExitCannotOpenFile, "unable to open input file: " + pathText(inputPath));
    }
    const FrequencyAnalysis analysis = analyzeFrequencies(input);
    const HuffmanTree tree(analysis.frequencies);
    const std::uint8_t paddingBits = expectedPaddingBits(analysis.frequencies, tree.codes());

    FileHeader header;
    header.paddingBits = paddingBits;
    header.originalSize = analysis.originalSize;
    header.symbolCount = countSymbols(analysis.frequencies);

    PendingOutput pending(outputPath);
    writeHeader(pending.stream(), header);
    writeFrequencyTable(pending.stream(), analysis.frequencies);

    if (analysis.uniqueSymbols > 1) {
        input.clear();
        input.seekg(0);
        if (!input) {
            throw HuffError(kExitIoError, "unable to rewind input file: " + pathText(inputPath));
        }
        if (encodeInputFile(input, pending.stream(), tree.codes(), analysis.frequencies) != paddingBits) {
            throw std::logic_error("padding calculation mismatch");
        }
    }
    return makeStatistics(analysis.originalSize, pending.commit());
}

}

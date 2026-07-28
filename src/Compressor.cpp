#include "huff/Compressor.hpp"

#include "huff/BitWriter.hpp"
#include "huff/Error.hpp"
#include "huff/FileFormat.hpp"
#include "huff/FrequencyAnalysis.hpp"
#include "huff/HuffmanTree.hpp"
#include "huff/PathUtils.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <stdexcept>
#include <string>
#include <system_error>

namespace huff {
namespace {

namespace fs = std::filesystem;

std::uint8_t encodeInputFile(const fs::path& inputPath, std::ostream& output, const CodeTable& codes)
{
    std::ifstream input(inputPath, std::ios::binary);
    if (!input) {
        throw HuffError(kExitCannotOpenFile, "unable to open input file: " + pathText(inputPath));
    }

    BitWriter writer(output);
    std::array<char, 64 * 1024> buffer{};

    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize bytesRead = input.gcount();

        for (std::streamsize index = 0; index < bytesRead; ++index) {
            const auto symbol = static_cast<unsigned char>(buffer[static_cast<std::size_t>(index)]);
            writer.writeBits(codes[symbol]);
        }
    }

    if (input.bad()) {
        throw HuffError(kExitIoError, "error while reading input file: " + pathText(inputPath));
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

    const FrequencyAnalysis analysis = analyzeFrequencies(inputPath);
    const HuffmanTree tree(analysis.frequencies);
    const std::uint8_t paddingBits = expectedPaddingBits(analysis.frequencies, tree.codes());

    FileHeader header;
    header.paddingBits = paddingBits;
    header.originalSize = analysis.originalSize;
    header.symbolCount = countSymbols(analysis.frequencies);

    const fs::path temporaryPath = temporaryOutputPath(outputPath);

    if (pathExists(temporaryPath)) {
        throw HuffError(kExitOutputAlreadyExists, "temporary output file already exists: " + pathText(temporaryPath));
    }

    try {
        std::ofstream output(temporaryPath, std::ios::binary);

        if (!output) {
            throw HuffError(kExitCannotOpenFile, "unable to open output file: " + pathText(outputPath));
        }

        writeHeader(output, header);
        writeFrequencyTable(output, analysis.frequencies);

        if (analysis.uniqueSymbols > 1) {
            const std::uint8_t actualPaddingBits = encodeInputFile(inputPath, output, tree.codes());

            if (actualPaddingBits != paddingBits) {
                throw std::logic_error("padding calculation mismatch");
            }
        }

        output.close();

        if (!output) {
            throw HuffError(kExitIoError, "error while writing output file: " + pathText(outputPath));
        }

        if (pathExists(outputPath)) {
            throw HuffError(kExitOutputAlreadyExists, "output file already exists: " + pathText(outputPath));
        }

        std::error_code renameError;
        fs::rename(temporaryPath, outputPath, renameError);

        if (renameError) {
            throw HuffError(kExitIoError, "unable to finalize output file: " + pathText(outputPath));
        }

        std::error_code sizeError;
        const std::uint64_t compressedSize = fs::file_size(outputPath, sizeError);

        if (sizeError) {
            throw HuffError(kExitIoError, "unable to inspect output file: " + pathText(outputPath));
        }

        return makeStatistics(analysis.originalSize, compressedSize);
    } catch (...) {
        removeIfExists(temporaryPath);
        throw;
    }
}

}

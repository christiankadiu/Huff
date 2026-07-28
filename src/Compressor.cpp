#include "huff/Compressor.hpp"

#include "huff/BitWriter.hpp"
#include "huff/Error.hpp"
#include "huff/FileFormat.hpp"
#include "huff/FrequencyAnalysis.hpp"
#include "huff/HuffmanTree.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#include <system_error>

namespace huff {
namespace {

namespace fs = std::filesystem;

std::string pathText(const fs::path& path)
{
    return path.string();
}

bool pathExists(const fs::path& path)
{
    std::error_code error;
    const bool exists = fs::exists(path, error);

    if (error) {
        throw HuffError(kExitGenericError, "unable to inspect path: " + pathText(path));
    }

    return exists;
}

bool isRegularFile(const fs::path& path)
{
    std::error_code error;
    const bool regularFile = fs::is_regular_file(path, error);

    if (error) {
        throw HuffError(kExitGenericError, "unable to inspect path: " + pathText(path));
    }

    return regularFile;
}

bool areSameExistingPath(const fs::path& left, const fs::path& right)
{
    std::error_code error;
    const bool equivalent = fs::equivalent(left, right, error);
    return !error && equivalent;
}

bool areSameLexicalPath(const fs::path& left, const fs::path& right)
{
    return fs::absolute(left).lexically_normal() == fs::absolute(right).lexically_normal();
}

void validateInputOutputPaths(const fs::path& inputPath, const fs::path& outputPath)
{
    if (inputPath.empty() || outputPath.empty()) {
        throw HuffError(kExitInvalidArguments, "input and output paths are required");
    }

    if (!pathExists(inputPath)) {
        throw HuffError(kExitInputNotFound, "input file does not exist: " + pathText(inputPath));
    }

    if (!isRegularFile(inputPath)) {
        throw HuffError(kExitInputNotFound, "input path is not a regular file: " + pathText(inputPath));
    }

    if (pathExists(outputPath)) {
        if (areSameExistingPath(inputPath, outputPath)) {
            throw HuffError(kExitInvalidArguments, "input and output paths must be different");
        }

        throw HuffError(kExitOutputAlreadyExists, "output file already exists: " + pathText(outputPath));
    }

    if (areSameLexicalPath(inputPath, outputPath)) {
        throw HuffError(kExitInvalidArguments, "input and output paths must be different");
    }
}

std::uint64_t checkedMultiply(std::uint64_t left, std::uint64_t right)
{
    if (left != 0 && right > std::numeric_limits<std::uint64_t>::max() / left) {
        throw std::overflow_error("encoded bit count overflow");
    }

    return left * right;
}

std::uint64_t checkedAdd(std::uint64_t left, std::uint64_t right)
{
    if (left > std::numeric_limits<std::uint64_t>::max() - right) {
        throw std::overflow_error("encoded bit count overflow");
    }

    return left + right;
}

std::uint8_t calculatePaddingBits(const FrequencyAnalysis& analysis, const CodeTable& codes)
{
    if (analysis.uniqueSymbols <= 1) {
        return 0;
    }

    std::uint64_t bitCount = 0;

    for (std::size_t symbol = 0; symbol < analysis.frequencies.size(); ++symbol) {
        const std::uint64_t frequency = analysis.frequencies[symbol];

        if (frequency == 0) {
            continue;
        }

        const std::uint64_t codeLength = static_cast<std::uint64_t>(codes[symbol].size());
        bitCount = checkedAdd(bitCount, checkedMultiply(frequency, codeLength));
    }

    const std::uint8_t remainder = static_cast<std::uint8_t>(bitCount % 8U);
    return remainder == 0 ? 0 : static_cast<std::uint8_t>(8U - remainder);
}

fs::path temporaryOutputPath(const fs::path& outputPath)
{
    fs::path temporaryPath = outputPath;
    temporaryPath += ".tmp";
    return temporaryPath;
}

void removeIfExists(const fs::path& path)
{
    std::error_code error;
    fs::remove(path, error);
}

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
    const std::uint8_t paddingBits = calculatePaddingBits(analysis, tree.codes());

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

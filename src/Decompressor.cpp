#include "huff/Decompressor.hpp"

#include "huff/BitReader.hpp"
#include "huff/Error.hpp"
#include "huff/FileFormat.hpp"
#include "huff/HuffmanTree.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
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

std::uint64_t checkedAdd(std::uint64_t left, std::uint64_t right)
{
    if (left > std::numeric_limits<std::uint64_t>::max() - right) {
        throw std::overflow_error("integer overflow");
    }

    return left + right;
}

std::uint64_t checkedMultiply(std::uint64_t left, std::uint64_t right)
{
    if (left != 0 && right > std::numeric_limits<std::uint64_t>::max() / left) {
        throw std::overflow_error("integer overflow");
    }

    return left * right;
}

std::uint64_t fileSizeOf(const fs::path& path)
{
    std::error_code error;
    const std::uintmax_t size = fs::file_size(path, error);

    if (error) {
        throw HuffError(kExitIoError, "unable to inspect file: " + pathText(path));
    }

    if (size > std::numeric_limits<std::uint64_t>::max()) {
        throw HuffError(kExitGenericError, "file is too large: " + pathText(path));
    }

    return static_cast<std::uint64_t>(size);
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

std::uint8_t singleSymbol(const FrequencyTable& frequencies)
{
    for (std::size_t symbol = 0; symbol < frequencies.size(); ++symbol) {
        if (frequencies[symbol] > 0) {
            return static_cast<std::uint8_t>(symbol);
        }
    }

    throw HuffError(kExitCorruptFile, "missing symbol frequency");
}

void writeRepeatedSymbol(std::ostream& output, std::uint8_t symbol, std::uint64_t count)
{
    std::array<char, 64 * 1024> buffer{};
    buffer.fill(static_cast<char>(symbol));
    const std::uint64_t bufferSize = static_cast<std::uint64_t>(buffer.size());

    while (count > 0) {
        const std::uint64_t chunkSize = count < bufferSize ? count : bufferSize;
        output.write(buffer.data(), static_cast<std::streamsize>(chunkSize));

        if (!output) {
            throw HuffError(kExitIoError, "error while writing output file");
        }

        count -= chunkSize;
    }
}

std::uint64_t validateBitstreamMetadata(std::uint64_t compressedSize, const FileHeader& header, const FrequencyTable& frequencies, const CodeTable& codes)
{
    const std::uint64_t bitCount = encodedBitCount(frequencies, codes);
    const std::uint8_t paddingBits = expectedPaddingBits(frequencies, codes);

    if (header.paddingBits != paddingBits) {
        throw HuffError(kExitCorruptFile, "padding bits mismatch");
    }

    const std::uint64_t metadataSize = checkedAdd(kHeaderSize, checkedMultiply(header.symbolCount, kFrequencyEntrySize));
    const std::uint64_t expectedSize = checkedAdd(metadataSize, bitstreamByteCount(bitCount, header.paddingBits));

    if (compressedSize != expectedSize) {
        throw HuffError(kExitCorruptFile, "compressed file size mismatch");
    }

    return bitCount;
}

void decodeBitstream(std::istream& input, std::ostream& output, const HuffmanTree& tree, std::uint64_t originalSize, std::uint64_t expectedBitCount, std::uint8_t paddingBits)
{
    const std::shared_ptr<HuffmanNode>& root = tree.root();

    if (!root) {
        if (originalSize == 0) {
            return;
        }

        throw HuffError(kExitCorruptFile, "missing Huffman tree");
    }

    BitReader reader(input);
    const HuffmanNode* current = root.get();
    std::uint64_t bytesWritten = 0;
    std::uint64_t bitsRead = 0;

    while (bytesWritten < originalSize) {
        bool bit = false;

        if (!reader.readBit(bit)) {
            throw HuffError(kExitCorruptFile, "compressed bitstream is truncated");
        }

        ++bitsRead;

        if (bitsRead > expectedBitCount) {
            throw HuffError(kExitCorruptFile, "compressed bitstream size mismatch");
        }

        current = bit ? current->right.get() : current->left.get();

        if (!current) {
            throw HuffError(kExitCorruptFile, "invalid compressed bitstream");
        }

        if (current->isLeaf()) {
            output.put(static_cast<char>(static_cast<unsigned char>(current->symbol)));

            if (!output) {
                throw HuffError(kExitIoError, "error while writing output file");
            }

            current = root.get();
            ++bytesWritten;
        }
    }

    if (bitsRead != expectedBitCount) {
        throw HuffError(kExitCorruptFile, "compressed bitstream size mismatch");
    }

    for (std::uint8_t index = 0; index < paddingBits; ++index) {
        bool bit = false;

        if (!reader.readBit(bit)) {
            throw HuffError(kExitCorruptFile, "compressed bitstream is truncated");
        }

        if (bit) {
            throw HuffError(kExitCorruptFile, "invalid padding bits");
        }
    }

    bool trailingBit = false;

    if (reader.readBit(trailingBit)) {
        throw HuffError(kExitCorruptFile, "unexpected data after bitstream");
    }
}

DecompressionStatistics makeStatistics(std::uint64_t compressedSize, std::uint64_t decompressedSize)
{
    DecompressionStatistics statistics;
    statistics.compressedSize = compressedSize;
    statistics.decompressedSize = decompressedSize;
    return statistics;
}

}

DecompressionStatistics Decompressor::decompress(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath)
{
    validateInputOutputPaths(inputPath, outputPath);

    const std::uint64_t compressedSize = fileSizeOf(inputPath);
    const fs::path temporaryPath = temporaryOutputPath(outputPath);

    if (pathExists(temporaryPath)) {
        throw HuffError(kExitOutputAlreadyExists, "temporary output file already exists: " + pathText(temporaryPath));
    }

    try {
        std::ifstream input(inputPath, std::ios::binary);

        if (!input) {
            throw HuffError(kExitCannotOpenFile, "unable to open input file: " + pathText(inputPath));
        }

        const FileHeader header = readHeader(input);
        const FrequencyTable frequencies = readFrequencyTable(input, header.symbolCount);
        validateHeaderAndFrequencies(header, frequencies);

        const HuffmanTree tree(frequencies);
        const std::uint64_t expectedBitCount = validateBitstreamMetadata(compressedSize, header, frequencies, tree.codes());

        std::ofstream output(temporaryPath, std::ios::binary);

        if (!output) {
            throw HuffError(kExitCannotOpenFile, "unable to open output file: " + pathText(outputPath));
        }

        if (header.symbolCount == 1) {
            writeRepeatedSymbol(output, singleSymbol(frequencies), header.originalSize);
        } else {
            decodeBitstream(input, output, tree, header.originalSize, expectedBitCount, header.paddingBits);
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

        return makeStatistics(compressedSize, header.originalSize);
    } catch (...) {
        removeIfExists(temporaryPath);
        throw;
    }
}

}

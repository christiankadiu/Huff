#include "huff/Decompressor.hpp"

#include "huff/BitReader.hpp"
#include "huff/CheckedMath.hpp"
#include "huff/Error.hpp"
#include "huff/FileFormat.hpp"
#include "huff/HuffmanTree.hpp"
#include "huff/PathUtils.hpp"
#include "huff/PendingOutput.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <ostream>
#include <string>

namespace huff {
namespace {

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

void decodeBitstream(std::istream& input, std::ostream& output, const HuffmanTree& tree, FrequencyTable remaining, std::uint64_t originalSize, std::uint64_t expectedBitCount, std::uint8_t paddingBits)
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
            const auto symbol = static_cast<unsigned char>(current->symbol);
            if (remaining[symbol] == 0) {
                throw HuffError(kExitCorruptFile, "decoded symbol frequencies do not match archive");
            }
            --remaining[symbol];
            output.put(static_cast<char>(symbol));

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

DecompressionStatistics Decompressor::decompress(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath,
                                                   std::uint64_t maxOutputBytes)
{
    validateInputOutputPaths(inputPath, outputPath);

    std::ifstream input(inputPath, std::ios::binary);
    if (!input) {
        throw HuffError(kExitCannotOpenFile, "unable to open input file: " + pathText(inputPath));
    }
    const auto compressedSize = inputStreamSize(input);
    const FileHeader header = readHeader(input);
    if (header.originalSize > maxOutputBytes) {
        throw HuffError(kExitOutputLimit, "declared output exceeds the limit of " +
                        std::to_string(maxOutputBytes) + " bytes (see --max-output-bytes)");
    }
    const FrequencyTable frequencies = readFrequencyTable(input, header.symbolCount);
    validateHeaderAndFrequencies(header, frequencies);

    const HuffmanTree tree(frequencies);
    const auto bitCount = validateBitstreamMetadata(compressedSize, header, frequencies, tree.codes());
    PendingOutput pending(outputPath);
    if (header.symbolCount == 1) {
        writeRepeatedSymbol(pending.stream(), singleSymbol(frequencies), header.originalSize);
    } else {
        decodeBitstream(input, pending.stream(), tree, frequencies, header.originalSize, bitCount, header.paddingBits);
    }
    pending.commit();
    return makeStatistics(compressedSize, header.originalSize);
}

}

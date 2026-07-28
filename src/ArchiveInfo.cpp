#include "huff/ArchiveInfo.hpp"

#include "huff/Error.hpp"
#include "huff/HuffmanTree.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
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

void validateInputPath(const fs::path& inputPath)
{
    if (inputPath.empty()) {
        throw HuffError(kExitInvalidArguments, "input path is required");
    }

    if (!pathExists(inputPath)) {
        throw HuffError(kExitInputNotFound, "input file does not exist: " + pathText(inputPath));
    }

    if (!isRegularFile(inputPath)) {
        throw HuffError(kExitInputNotFound, "input path is not a regular file: " + pathText(inputPath));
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

ArchiveInfo makeArchiveInfo(std::uint64_t compressedSize, const FileHeader& header, const FrequencyTable& frequencies)
{
    const HuffmanTree tree(frequencies);
    const std::uint64_t bitCount = encodedBitCount(frequencies, tree.codes());
    const std::uint8_t paddingBits = expectedPaddingBits(frequencies, tree.codes());

    if (header.paddingBits != paddingBits) {
        throw HuffError(kExitCorruptFile, "padding bits mismatch");
    }

    ArchiveInfo info;
    info.header = header;
    info.compressedSize = compressedSize;
    info.frequencyTableSize = checkedMultiply(header.symbolCount, kFrequencyEntrySize);
    info.bitstreamSize = bitstreamByteCount(bitCount, header.paddingBits);

    const std::uint64_t expectedSize = checkedAdd(checkedAdd(kHeaderSize, info.frequencyTableSize), info.bitstreamSize);

    if (compressedSize != expectedSize) {
        throw HuffError(kExitCorruptFile, "compressed file size mismatch");
    }

    return info;
}

}

ArchiveInfo readArchiveInfo(const std::filesystem::path& inputPath)
{
    validateInputPath(inputPath);

    std::ifstream input(inputPath, std::ios::binary);

    if (!input) {
        throw HuffError(kExitCannotOpenFile, "unable to open input file: " + pathText(inputPath));
    }

    const std::uint64_t compressedSize = fileSizeOf(inputPath);
    const FileHeader header = readHeader(input);
    const FrequencyTable frequencies = readFrequencyTable(input, header.symbolCount);

    validateHeaderAndFrequencies(header, frequencies);
    return makeArchiveInfo(compressedSize, header, frequencies);
}

}

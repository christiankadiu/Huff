#pragma once

#include "huff/Types.hpp"

#include <cstddef>
#include <cstdint>
#include <iosfwd>

namespace huff {

constexpr std::uint8_t kFileFormatVersion = 1;
constexpr std::size_t kHeaderSize = 18;
constexpr std::size_t kFrequencyEntrySize = 9;

struct FileHeader {
    std::uint8_t version = kFileFormatVersion;
    std::uint8_t flags = 0;
    std::uint8_t paddingBits = 0;
    std::uint8_t reserved = 0;
    std::uint64_t originalSize = 0;
    std::uint16_t symbolCount = 0;
};

void writeUint16LE(std::ostream& output, std::uint16_t value);
void writeUint64LE(std::ostream& output, std::uint64_t value);

std::uint16_t readUint16LE(std::istream& input);
std::uint64_t readUint64LE(std::istream& input);

std::uint16_t countSymbols(const FrequencyTable& frequencies);
std::uint64_t sumFrequencies(const FrequencyTable& frequencies);
std::uint64_t encodedBitCount(const FrequencyTable& frequencies, const CodeTable& codes);
std::uint8_t expectedPaddingBits(const FrequencyTable& frequencies, const CodeTable& codes);
std::uint64_t bitstreamByteCount(std::uint64_t bitCount, std::uint8_t paddingBits);

void validateHeader(const FileHeader& header);
void validateHeaderAndFrequencies(const FileHeader& header, const FrequencyTable& frequencies);

void writeHeader(std::ostream& output, const FileHeader& header);
FileHeader readHeader(std::istream& input);

void writeFrequencyTable(std::ostream& output, const FrequencyTable& frequencies);
FrequencyTable readFrequencyTable(std::istream& input, std::uint16_t symbolCount);

}

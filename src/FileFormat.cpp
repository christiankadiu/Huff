#include "huff/FileFormat.hpp"

#include "huff/Error.hpp"

#include <cstddef>
#include <istream>
#include <limits>
#include <ostream>
#include <stdexcept>

namespace huff {
namespace {

constexpr char kMagic[] = {'H', 'U', 'F', 'F'};

void writeByte(std::ostream& output, std::uint8_t value)
{
    output.put(static_cast<char>(value));

    if (!output) {
        throw std::runtime_error("error while writing file");
    }
}

std::uint8_t readByte(std::istream& input)
{
    const int value = input.get();

    if (value == std::char_traits<char>::eof()) {
        if (input.eof()) {
            throw HuffError(kExitCorruptFile, "unexpected end of file");
        }

        throw HuffError(kExitIoError, "error while reading file");
    }

    return static_cast<std::uint8_t>(value);
}

std::uint64_t checkedAdd(std::uint64_t left, std::uint64_t right)
{
    if (left > std::numeric_limits<std::uint64_t>::max() - right) {
        throw std::overflow_error("frequency sum overflow");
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

}

void writeUint16LE(std::ostream& output, std::uint16_t value)
{
    writeByte(output, static_cast<std::uint8_t>(value & 0xFFU));
    writeByte(output, static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
}

void writeUint64LE(std::ostream& output, std::uint64_t value)
{
    for (unsigned int shift = 0; shift < 64; shift += 8) {
        writeByte(output, static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

std::uint16_t readUint16LE(std::istream& input)
{
    std::uint16_t value = 0;
    value |= static_cast<std::uint16_t>(readByte(input));
    value |= static_cast<std::uint16_t>(readByte(input)) << 8U;
    return value;
}

std::uint64_t readUint64LE(std::istream& input)
{
    std::uint64_t value = 0;

    for (unsigned int shift = 0; shift < 64; shift += 8) {
        value |= static_cast<std::uint64_t>(readByte(input)) << shift;
    }

    return value;
}

std::uint16_t countSymbols(const FrequencyTable& frequencies)
{
    std::uint16_t count = 0;

    for (const std::uint64_t frequency : frequencies) {
        if (frequency > 0) {
            ++count;
        }
    }

    return count;
}

std::uint64_t sumFrequencies(const FrequencyTable& frequencies)
{
    std::uint64_t sum = 0;

    for (const std::uint64_t frequency : frequencies) {
        sum = checkedAdd(sum, frequency);
    }

    return sum;
}

std::uint64_t encodedBitCount(const FrequencyTable& frequencies, const CodeTable& codes)
{
    if (countSymbols(frequencies) <= 1) {
        return 0;
    }

    std::uint64_t bitCount = 0;

    for (std::size_t symbol = 0; symbol < frequencies.size(); ++symbol) {
        const std::uint64_t frequency = frequencies[symbol];

        if (frequency == 0) {
            continue;
        }

        if (codes[symbol].empty()) {
            throw std::logic_error("missing Huffman code");
        }

        bitCount = checkedAdd(bitCount, checkedMultiply(frequency, static_cast<std::uint64_t>(codes[symbol].size())));
    }

    return bitCount;
}

std::uint8_t expectedPaddingBits(const FrequencyTable& frequencies, const CodeTable& codes)
{
    const std::uint64_t bitCount = encodedBitCount(frequencies, codes);
    const std::uint8_t remainder = static_cast<std::uint8_t>(bitCount % 8U);
    return remainder == 0 ? 0 : static_cast<std::uint8_t>(8U - remainder);
}

std::uint64_t bitstreamByteCount(std::uint64_t bitCount, std::uint8_t paddingBits)
{
    return checkedAdd(bitCount, paddingBits) / 8U;
}

void validateHeader(const FileHeader& header)
{
    if (header.version != kFileFormatVersion) {
        throw HuffError(kExitInvalidFormat, "unsupported file format version");
    }

    if (header.flags != 0) {
        throw HuffError(kExitInvalidFormat, "unsupported file flags");
    }

    if (header.paddingBits > 7) {
        throw HuffError(kExitInvalidFormat, "invalid padding bits");
    }

    if (header.reserved != 0) {
        throw HuffError(kExitInvalidFormat, "invalid reserved field");
    }

    if (header.symbolCount > 256) {
        throw HuffError(kExitInvalidFormat, "invalid symbol count");
    }
}

void validateHeaderAndFrequencies(const FileHeader& header, const FrequencyTable& frequencies)
{
    validateHeader(header);

    if (countSymbols(frequencies) != header.symbolCount) {
        throw HuffError(kExitCorruptFile, "symbol count mismatch");
    }

    if (sumFrequencies(frequencies) != header.originalSize) {
        throw HuffError(kExitCorruptFile, "original size mismatch");
    }
}

void writeHeader(std::ostream& output, const FileHeader& header)
{
    validateHeader(header);

    for (const char character : kMagic) {
        writeByte(output, static_cast<std::uint8_t>(character));
    }

    writeByte(output, header.version);
    writeByte(output, header.flags);
    writeByte(output, header.paddingBits);
    writeByte(output, header.reserved);
    writeUint64LE(output, header.originalSize);
    writeUint16LE(output, header.symbolCount);
}

FileHeader readHeader(std::istream& input)
{
    for (const char character : kMagic) {
        if (readByte(input) != static_cast<std::uint8_t>(character)) {
            throw HuffError(kExitInvalidFormat, "invalid file format");
        }
    }

    FileHeader header;
    header.version = readByte(input);
    header.flags = readByte(input);
    header.paddingBits = readByte(input);
    header.reserved = readByte(input);
    header.originalSize = readUint64LE(input);
    header.symbolCount = readUint16LE(input);

    validateHeader(header);
    return header;
}

void writeFrequencyTable(std::ostream& output, const FrequencyTable& frequencies)
{
    for (std::size_t symbol = 0; symbol < frequencies.size(); ++symbol) {
        const std::uint64_t frequency = frequencies[symbol];

        if (frequency == 0) {
            continue;
        }

        writeByte(output, static_cast<std::uint8_t>(symbol));
        writeUint64LE(output, frequency);
    }
}

FrequencyTable readFrequencyTable(std::istream& input, std::uint16_t symbolCount)
{
    if (symbolCount > 256) {
        throw HuffError(kExitInvalidFormat, "invalid symbol count");
    }

    FrequencyTable frequencies{};

    for (std::uint16_t index = 0; index < symbolCount; ++index) {
        const std::uint8_t symbol = readByte(input);
        const std::uint64_t frequency = readUint64LE(input);

        if (frequency == 0) {
            throw HuffError(kExitCorruptFile, "invalid symbol frequency");
        }

        if (frequencies[symbol] != 0) {
            throw HuffError(kExitCorruptFile, "duplicate symbol frequency");
        }

        frequencies[symbol] = frequency;
    }

    return frequencies;
}

}

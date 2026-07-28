#include "huff/BitWriter.hpp"

#include "huff/Error.hpp"

#include <ostream>

namespace huff {

BitWriter::BitWriter(std::ostream& output)
    : output_(output)
{
}

void BitWriter::writeBit(bool bit)
{
    if (bit) {
        buffer_ |= static_cast<std::uint8_t>(1U << (7U - bitCount_));
    }

    ++bitCount_;

    if (bitCount_ == 8) {
        output_.put(static_cast<char>(buffer_));

        if (!output_) {
            throw HuffError(kExitIoError, "error while writing bitstream");
        }

        buffer_ = 0;
        bitCount_ = 0;
    }
}

void BitWriter::writeBits(const std::vector<bool>& bits)
{
    for (const bool bit : bits) {
        writeBit(bit);
    }
}

std::uint8_t BitWriter::flush()
{
    if (bitCount_ == 0) {
        return 0;
    }

    output_.put(static_cast<char>(buffer_));

    if (!output_) {
        throw HuffError(kExitIoError, "error while flushing bitstream");
    }

    const std::uint8_t paddingBits = static_cast<std::uint8_t>(8 - bitCount_);
    buffer_ = 0;
    bitCount_ = 0;
    return paddingBits;
}

}

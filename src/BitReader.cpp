#include "huff/BitReader.hpp"

#include "huff/Error.hpp"

#include <istream>

namespace huff {

BitReader::BitReader(std::istream& input)
    : input_(input)
{
}

bool BitReader::readBit(bool& bit)
{
    if (bitsRemaining_ == 0) {
        const int nextByte = input_.get();

        if (nextByte == std::char_traits<char>::eof()) {
            if (input_.eof()) {
                return false;
            }

            throw HuffError(kExitIoError, "error while reading bitstream");
        }

        buffer_ = static_cast<std::uint8_t>(nextByte);
        bitsRemaining_ = 8;
    }

    bit = ((buffer_ >> (bitsRemaining_ - 1U)) & 1U) != 0;
    --bitsRemaining_;
    return true;
}

}

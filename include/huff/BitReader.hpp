#pragma once

#include <cstdint>
#include <iosfwd>

namespace huff {

class BitReader {
public:
    explicit BitReader(std::istream& input);

    bool readBit(bool& bit);

private:
    std::istream& input_;
    std::uint8_t buffer_ = 0;
    std::uint8_t bitsRemaining_ = 0;
};

}

#pragma once

#include <cstdint>
#include <iosfwd>
#include <vector>

namespace huff {

class BitWriter {
public:
    explicit BitWriter(std::ostream& output);

    void writeBit(bool bit);
    void writeBits(const std::vector<bool>& bits);
    std::uint8_t flush();

private:
    std::ostream& output_;
    std::uint8_t buffer_ = 0;
    std::uint8_t bitCount_ = 0;
};

}

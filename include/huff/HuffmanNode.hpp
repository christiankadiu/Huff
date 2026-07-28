#pragma once

#include <cstdint>
#include <memory>

namespace huff {

struct HuffmanNode {
    std::uint64_t frequency = 0;
    int symbol = -1;
    std::uint16_t smallestSymbol = 0;
    std::shared_ptr<HuffmanNode> left;
    std::shared_ptr<HuffmanNode> right;

    bool isLeaf() const
    {
        return !left && !right;
    }
};

}

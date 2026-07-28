#pragma once

#include "huff/HuffmanNode.hpp"
#include "huff/Types.hpp"

#include <memory>

namespace huff {

class HuffmanTree {
public:
    explicit HuffmanTree(const FrequencyTable& frequencies);

    const CodeTable& codes() const;
    const std::shared_ptr<HuffmanNode>& root() const;

private:
    void build(const FrequencyTable& frequencies);
    void generateCodes(const std::shared_ptr<HuffmanNode>& node, HuffmanCode& currentCode);

    std::shared_ptr<HuffmanNode> root_;
    CodeTable codes_{};
};

}

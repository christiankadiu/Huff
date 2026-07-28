#include "huff/HuffmanTree.hpp"

#include <cstddef>
#include <limits>
#include <queue>
#include <stdexcept>
#include <utility>
#include <vector>

namespace huff {
namespace {

struct QueueItem {
    std::shared_ptr<HuffmanNode> node;
    std::uint64_t frequency = 0;
    std::uint16_t smallestSymbol = 0;
    std::uint64_t sequence = 0;
};

struct QueueItemGreater {
    bool operator()(const QueueItem& left, const QueueItem& right) const
    {
        if (left.frequency != right.frequency) {
            return left.frequency > right.frequency;
        }

        if (left.smallestSymbol != right.smallestSymbol) {
            return left.smallestSymbol > right.smallestSymbol;
        }

        return left.sequence > right.sequence;
    }
};

std::uint64_t checkedAdd(std::uint64_t left, std::uint64_t right)
{
    if (left > std::numeric_limits<std::uint64_t>::max() - right) {
        throw std::overflow_error("frequency sum overflow");
    }

    return left + right;
}

}

HuffmanTree::HuffmanTree(const FrequencyTable& frequencies)
{
    build(frequencies);
}

const CodeTable& HuffmanTree::codes() const
{
    return codes_;
}

const std::shared_ptr<HuffmanNode>& HuffmanTree::root() const
{
    return root_;
}

void HuffmanTree::build(const FrequencyTable& frequencies)
{
    codes_ = CodeTable{};
    root_.reset();

    std::priority_queue<QueueItem, std::vector<QueueItem>, QueueItemGreater> queue;
    std::uint64_t sequence = 0;

    for (std::size_t symbol = 0; symbol < frequencies.size(); ++symbol) {
        const std::uint64_t frequency = frequencies[symbol];

        if (frequency == 0) {
            continue;
        }

        auto node = std::make_shared<HuffmanNode>();
        node->frequency = frequency;
        node->symbol = static_cast<int>(symbol);
        node->smallestSymbol = static_cast<std::uint16_t>(symbol);

        queue.push(QueueItem{node, frequency, node->smallestSymbol, sequence});
        ++sequence;
    }

    if (queue.empty()) {
        return;
    }

    while (queue.size() > 1) {
        QueueItem left = queue.top();
        queue.pop();

        QueueItem right = queue.top();
        queue.pop();

        auto parent = std::make_shared<HuffmanNode>();
        parent->frequency = checkedAdd(left.frequency, right.frequency);
        parent->smallestSymbol = left.smallestSymbol < right.smallestSymbol ? left.smallestSymbol : right.smallestSymbol;
        parent->left = std::move(left.node);
        parent->right = std::move(right.node);

        queue.push(QueueItem{parent, parent->frequency, parent->smallestSymbol, sequence});
        ++sequence;
    }

    root_ = queue.top().node;

    HuffmanCode currentCode;
    generateCodes(root_, currentCode);
}

void HuffmanTree::generateCodes(const std::shared_ptr<HuffmanNode>& node, HuffmanCode& currentCode)
{
    if (!node) {
        return;
    }

    if (node->isLeaf()) {
        HuffmanCode code = currentCode;

        if (code.empty()) {
            code.push_back(false);
        }

        codes_[static_cast<std::size_t>(node->symbol)] = std::move(code);
        return;
    }

    currentCode.push_back(false);
    generateCodes(node->left, currentCode);
    currentCode.pop_back();

    currentCode.push_back(true);
    generateCodes(node->right, currentCode);
    currentCode.pop_back();
}

}

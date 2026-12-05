#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>

namespace huff {

class PendingOutput {
public:
    explicit PendingOutput(const std::filesystem::path& destination);
    ~PendingOutput();
    PendingOutput(const PendingOutput&) = delete;
    PendingOutput& operator=(const PendingOutput&) = delete;

    std::ostream& stream() { return stream_; }
    std::uint64_t commit();

private:
    std::filesystem::path destination_;
    std::filesystem::path directory_;
    std::filesystem::path temporary_;
    std::ofstream stream_;
};

}

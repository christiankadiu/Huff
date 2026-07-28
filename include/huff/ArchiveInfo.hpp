#pragma once

#include "huff/FileFormat.hpp"

#include <cstdint>
#include <filesystem>

namespace huff {

struct ArchiveInfo {
    FileHeader header;
    std::uint64_t compressedSize = 0;
    std::uint64_t frequencyTableSize = 0;
    std::uint64_t bitstreamSize = 0;
};

ArchiveInfo readArchiveInfo(const std::filesystem::path& inputPath);

}

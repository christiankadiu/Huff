#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace huff {

std::string pathText(const std::filesystem::path& path);
bool pathExists(const std::filesystem::path& path);
bool isRegularFile(const std::filesystem::path& path);
bool areSameExistingPath(const std::filesystem::path& left, const std::filesystem::path& right);
bool areSameLexicalPath(const std::filesystem::path& left, const std::filesystem::path& right);
std::uint64_t fileSizeOf(const std::filesystem::path& path);
std::filesystem::path temporaryOutputPath(const std::filesystem::path& outputPath);
void removeIfExists(const std::filesystem::path& path);
void validateInputPath(const std::filesystem::path& inputPath);
void validateInputOutputPaths(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath);

}

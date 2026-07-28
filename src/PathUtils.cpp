#include "huff/PathUtils.hpp"

#include "huff/Error.hpp"

#include <limits>
#include <system_error>

namespace huff {

namespace fs = std::filesystem;

std::string pathText(const fs::path& path)
{
    return path.string();
}

bool pathExists(const fs::path& path)
{
    std::error_code error;
    const bool exists = fs::exists(path, error);

    if (error) {
        throw HuffError(kExitGenericError, "unable to inspect path: " + pathText(path));
    }

    return exists;
}

bool isRegularFile(const fs::path& path)
{
    std::error_code error;
    const bool regularFile = fs::is_regular_file(path, error);

    if (error) {
        throw HuffError(kExitGenericError, "unable to inspect path: " + pathText(path));
    }

    return regularFile;
}

bool areSameExistingPath(const fs::path& left, const fs::path& right)
{
    std::error_code error;
    const bool equivalent = fs::equivalent(left, right, error);
    return !error && equivalent;
}

bool areSameLexicalPath(const fs::path& left, const fs::path& right)
{
    return fs::absolute(left).lexically_normal() == fs::absolute(right).lexically_normal();
}

std::uint64_t fileSizeOf(const fs::path& path)
{
    std::error_code error;
    const std::uintmax_t size = fs::file_size(path, error);

    if (error) {
        throw HuffError(kExitIoError, "unable to inspect file: " + pathText(path));
    }

    if (size > std::numeric_limits<std::uint64_t>::max()) {
        throw HuffError(kExitGenericError, "file is too large: " + pathText(path));
    }

    return static_cast<std::uint64_t>(size);
}

fs::path temporaryOutputPath(const fs::path& outputPath)
{
    fs::path temporaryPath = outputPath;
    temporaryPath += ".tmp";
    return temporaryPath;
}

void removeIfExists(const fs::path& path)
{
    std::error_code error;
    fs::remove(path, error);
}

void validateInputPath(const fs::path& inputPath)
{
    if (inputPath.empty()) {
        throw HuffError(kExitInvalidArguments, "input path is required");
    }

    if (!pathExists(inputPath)) {
        throw HuffError(kExitInputNotFound, "input file does not exist: " + pathText(inputPath));
    }

    if (!isRegularFile(inputPath)) {
        throw HuffError(kExitInputNotFound, "input path is not a regular file: " + pathText(inputPath));
    }
}

void validateInputOutputPaths(const fs::path& inputPath, const fs::path& outputPath)
{
    if (inputPath.empty() || outputPath.empty()) {
        throw HuffError(kExitInvalidArguments, "input and output paths are required");
    }

    if (!pathExists(inputPath)) {
        throw HuffError(kExitInputNotFound, "input file does not exist: " + pathText(inputPath));
    }

    if (!isRegularFile(inputPath)) {
        throw HuffError(kExitInputNotFound, "input path is not a regular file: " + pathText(inputPath));
    }

    if (pathExists(outputPath)) {
        if (areSameExistingPath(inputPath, outputPath)) {
            throw HuffError(kExitInvalidArguments, "input and output paths must be different");
        }

        throw HuffError(kExitOutputAlreadyExists, "output file already exists: " + pathText(outputPath));
    }

    if (areSameLexicalPath(inputPath, outputPath)) {
        throw HuffError(kExitInvalidArguments, "input and output paths must be different");
    }
}

}

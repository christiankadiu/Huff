#include "huff/PendingOutput.hpp"

#include "huff/Error.hpp"
#include "huff/PathUtils.hpp"

#include <cerrno>
#include <random>
#include <string>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#ifdef __linux__
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
#endif

namespace huff {
namespace {

namespace fs = std::filesystem;

bool createStagingDirectory(const fs::path& path, std::error_code& error)
{
#ifdef _WIN32
    return fs::create_directory(path, error);
#else
    if (::mkdir(path.c_str(), 0700) == 0) {
        return true;
    }
    error = std::error_code(errno, std::generic_category());
    return false;
#endif
}

std::error_code publish(const fs::path& from, const fs::path& to)
{
#ifdef _WIN32
    if (::MoveFileExW(from.c_str(), to.c_str(), 0)) {
        return {};
    }
    return {static_cast<int>(::GetLastError()), std::system_category()};
#else
#if defined(SYS_renameat2) && defined(RENAME_NOREPLACE)
    if (::syscall(SYS_renameat2, AT_FDCWD, from.c_str(), AT_FDCWD, to.c_str(), RENAME_NOREPLACE) == 0) {
        return {};
    }
    if (errno != ENOSYS && errno != EINVAL && errno != EOPNOTSUPP) {
        return {errno, std::generic_category()};
    }
#endif
    // Creating the link fails atomically if the destination already exists.
    std::error_code error;
    fs::create_hard_link(from, to, error);
    return error;
#endif
}

}

PendingOutput::PendingOutput(const fs::path& destination) : destination_(destination)
{
    std::random_device random;
    for (int attempt = 0; attempt < 32; ++attempt) {
        directory_ = destination.parent_path() / (".huff-" + std::to_string(random()) + "-" + std::to_string(random()));
        temporary_ = directory_ / "data";
        std::error_code error;
        if (createStagingDirectory(directory_, error)) {
            try {
                stream_.open(temporary_, std::ios::binary);
                if (!stream_) {
                    throw HuffError(kExitCannotOpenFile, "unable to open output file: " + pathText(destination));
                }
#ifndef _WIN32
                fs::permissions(temporary_, fs::perms::owner_read | fs::perms::owner_write);
#endif
            } catch (...) {
                stream_.close();
                removeIfExists(temporary_);
                removeIfExists(directory_);
                throw;
            }
            return;
        }
        if (error && error != std::errc::file_exists) {
            break;
        }
    }
    throw HuffError(kExitCannotOpenFile, "unable to create temporary output for: " + pathText(destination));
}

PendingOutput::~PendingOutput()
{
    if (stream_.is_open()) {
        stream_.close();
    }
    removeIfExists(temporary_);
    removeIfExists(directory_);
}

std::uint64_t PendingOutput::commit()
{
    stream_.close();
    if (!stream_) {
        throw HuffError(kExitIoError, "error while writing output file: " + pathText(destination_));
    }
    const auto size = fileSizeOf(temporary_);
    const auto error = publish(temporary_, destination_);
    if (error == std::errc::file_exists) {
        throw HuffError(kExitOutputAlreadyExists, "output file already exists: " + pathText(destination_));
    }
    if (error) {
        throw HuffError(kExitIoError, "unable to finalize output file: " + pathText(destination_));
    }
    return size;
}

}

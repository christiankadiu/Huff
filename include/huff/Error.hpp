#pragma once

#include <stdexcept>
#include <string>

namespace huff {

constexpr int kExitSuccess = 0;
constexpr int kExitGenericError = 1;
constexpr int kExitInvalidArguments = 2;
constexpr int kExitInputNotFound = 3;
constexpr int kExitCannotOpenFile = 4;
constexpr int kExitInvalidFormat = 5;
constexpr int kExitCorruptFile = 6;
constexpr int kExitOutputAlreadyExists = 7;
constexpr int kExitIoError = 8;
constexpr int kExitOutputLimit = 9;

class HuffError : public std::runtime_error {
public:
    HuffError(int exitCode, std::string message)
        : std::runtime_error(message)
        , exitCode_(exitCode)
    {
    }

    int exitCode() const noexcept
    {
        return exitCode_;
    }

private:
    int exitCode_;
};

}

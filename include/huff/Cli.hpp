#pragma once

#include <iosfwd>
#include <string>

namespace huff {

constexpr int kExitSuccess = 0;
constexpr int kExitGenericError = 1;
constexpr int kExitInvalidArguments = 2;

enum class CommandType {
    Help,
    Version,
    Compress,
    Decompress,
    Info
};

struct CliCommand {
    CommandType type = CommandType::Help;
    std::string inputPath;
    std::string outputPath;
};

struct CliParseResult {
    bool valid = false;
    CliCommand command;
    std::string errorMessage;
};

std::string versionText();
std::string helpText();

CliParseResult parseCli(int argc, const char* const argv[]);
int runCli(int argc, const char* const argv[], std::ostream& output, std::ostream& error);

}

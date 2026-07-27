#include "huff/Cli.hpp"

#include <ostream>
#include <string>
#include <utility>

#ifndef HUFF_VERSION
#define HUFF_VERSION "0.0.0"
#endif

namespace huff {
namespace {

bool isHelpArgument(const std::string& argument)
{
    return argument == "--help" || argument == "-h";
}

CliParseResult validResult(CommandType type)
{
    CliParseResult result;
    result.valid = true;
    result.command.type = type;
    return result;
}

CliParseResult validResult(CommandType type, std::string inputPath)
{
    CliParseResult result = validResult(type);
    result.command.inputPath = std::move(inputPath);
    return result;
}

CliParseResult validResult(CommandType type, std::string inputPath, std::string outputPath)
{
    CliParseResult result = validResult(type);
    result.command.inputPath = std::move(inputPath);
    result.command.outputPath = std::move(outputPath);
    return result;
}

CliParseResult invalidResult(std::string message)
{
    CliParseResult result;
    result.errorMessage = std::move(message);
    return result;
}

}

std::string versionText()
{
    return std::string("huff ") + HUFF_VERSION + '\n';
}

std::string helpText()
{
    return
        "Usage:\n"
        "  huff --help\n"
        "  huff --version\n";
}

CliParseResult parseCli(int argc, const char* const argv[])
{
    if (argc == 2) {
        const std::string argument = argv[1];

        if (isHelpArgument(argument)) {
            return validResult(CommandType::Help);
        }

        if (argument == "--version") {
            return validResult(CommandType::Version);
        }
    }

    if (argc >= 2) {
        const std::string command = argv[1];

        if (command == "compress") {
            if (argc == 4) {
                return validResult(CommandType::Compress, argv[2], argv[3]);
            }

            return invalidResult("compress requires input and output paths");
        }

        if (command == "decompress") {
            if (argc == 4) {
                return validResult(CommandType::Decompress, argv[2], argv[3]);
            }

            return invalidResult("decompress requires input and output paths");
        }

        if (command == "info") {
            if (argc == 3) {
                return validResult(CommandType::Info, argv[2]);
            }

            return invalidResult("info requires one input path");
        }
    }

    return invalidResult("invalid arguments");
}

int runCli(int argc, const char* const argv[], std::ostream& output, std::ostream& error)
{
    const CliParseResult parseResult = parseCli(argc, argv);

    if (!parseResult.valid) {
        error << "Error: " << parseResult.errorMessage << "\n\n";
        error << helpText();
        return kExitInvalidArguments;
    }

    if (parseResult.command.type == CommandType::Help) {
        output << helpText();
        return kExitSuccess;
    }

    if (parseResult.command.type == CommandType::Version) {
        output << versionText();
        return kExitSuccess;
    }

    error << "Error: command is unavailable\n";
    return kExitGenericError;
}

}

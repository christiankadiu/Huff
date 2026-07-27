#include "huff/Cli.hpp"

#include <ostream>
#include <string>

#ifndef HUFF_VERSION
#define HUFF_VERSION "0.0.0"
#endif

namespace huff {
namespace {

bool isHelpArgument(const std::string& argument)
{
    return argument == "--help" || argument == "-h";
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

int runCli(int argc, const char* const argv[], std::ostream& output, std::ostream& error)
{
    if (argc == 2) {
        const std::string argument = argv[1];

        if (isHelpArgument(argument)) {
            output << helpText();
            return kExitSuccess;
        }

        if (argument == "--version") {
            output << versionText();
            return kExitSuccess;
        }
    }

    error << "Error: invalid arguments\n\n";
    error << helpText();
    return kExitInvalidArguments;
}

}

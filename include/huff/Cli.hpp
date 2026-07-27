#pragma once

#include <iosfwd>
#include <string>

namespace huff {

constexpr int kExitSuccess = 0;
constexpr int kExitInvalidArguments = 2;

std::string versionText();
std::string helpText();

int runCli(int argc, const char* const argv[], std::ostream& output, std::ostream& error);

}

#include "huff/Cli.hpp"

#include <iostream>

int main(int argc, char* argv[])
{
    return huff::runCli(argc, argv, std::cout, std::cerr);
}

#include "huff/Cli.hpp"

#include "huff/ArchiveInfo.hpp"
#include "huff/Compressor.hpp"
#include "huff/Decompressor.hpp"
#include "huff/Error.hpp"
#include "huff/PathUtils.hpp"

#include <charconv>
#include <exception>
#include <iomanip>
#include <ostream>
#include <string>
#include <string_view>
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

void printCompressionStatistics(std::ostream& output, const CliCommand& command, const CompressionStatistics& statistics)
{
    output << "Compression completed.\n\n";
    output << "Input file:       " << pathText(command.inputPath) << '\n';
    output << "Output file:      " << pathText(command.outputPath) << '\n';
    output << "Original size:    " << statistics.originalSize << " bytes\n";
    output << "Compressed size:  " << statistics.compressedSize << " bytes\n";
    output << "Space saved:      " << std::fixed << std::setprecision(2) << statistics.spaceSavingPercentage << "%\n";
}

void printDecompressionStatistics(std::ostream& output, const CliCommand& command, const DecompressionStatistics& statistics)
{
    output << "Decompression completed.\n\n";
    output << "Input file:        " << pathText(command.inputPath) << '\n';
    output << "Output file:       " << pathText(command.outputPath) << '\n';
    output << "Compressed size:   " << statistics.compressedSize << " bytes\n";
    output << "Decompressed size: " << statistics.decompressedSize << " bytes\n";
}

void printArchiveInfo(std::ostream& output, const ArchiveInfo& info)
{
    output << "Format:          HUFF\n";
    output << "Version:         " << static_cast<int>(info.header.version) << '\n';
    output << "Original size:   " << info.header.originalSize << " bytes\n";
    output << "Compressed size: " << info.compressedSize << " bytes\n";
    output << "Unique symbols:  " << info.header.symbolCount << '\n';
    output << "Padding bits:    " << static_cast<int>(info.header.paddingBits) << '\n';
    output << "Table size:      " << info.frequencyTableSize << " bytes\n";
    output << "Bitstream size:  " << info.bitstreamSize << " bytes\n";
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
        "  huff compress <input_file> <output_file>\n"
        "  huff decompress <input_file> <output_file> [--max-output-bytes N]\n"
        "  huff info <input_file>\n"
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

            if (argc == 6 && std::string_view(argv[4]) == "--max-output-bytes") {
                auto result = validResult(CommandType::Decompress, argv[2], argv[3]);
                const std::string_view value(argv[5]);
                const auto end = value.data() + value.size();
                auto parsed = std::from_chars(value.data(), end, result.command.maxOutputBytes);
                if (parsed.ec != std::errc{} || parsed.ptr != end) {
                    return invalidResult("--max-output-bytes requires a nonnegative integer in bytes");
                }
                return result;
            }
            return invalidResult("decompress requires input and output paths and an optional output limit");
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

    try {
        switch (parseResult.command.type) {
        case CommandType::Help:
            output << helpText();
            return kExitSuccess;

        case CommandType::Version:
            output << versionText();
            return kExitSuccess;

        case CommandType::Compress: {
            Compressor compressor;
            const CompressionStatistics statistics = compressor.compress(parseResult.command.inputPath, parseResult.command.outputPath);
            printCompressionStatistics(output, parseResult.command, statistics);
            return kExitSuccess;
        }

        case CommandType::Decompress: {
            Decompressor decompressor;
            const DecompressionStatistics statistics = decompressor.decompress(
                parseResult.command.inputPath, parseResult.command.outputPath, parseResult.command.maxOutputBytes);
            printDecompressionStatistics(output, parseResult.command, statistics);
            return kExitSuccess;
        }

        case CommandType::Info: {
            const ArchiveInfo info = readArchiveInfo(parseResult.command.inputPath);
            printArchiveInfo(output, info);
            return kExitSuccess;
        }
        }
    } catch (const HuffError& huffError) {
        error << "Error: " << huffError.what() << '\n';
        return huffError.exitCode();
    } catch (const std::exception& exception) {
        error << "Error: " << exception.what() << '\n';
        return kExitGenericError;
    }

    error << "Error: invalid command state\n";
    return kExitGenericError;
}

}

# Huff

Huff is a command-line tool for compressing and decompressing binary files with Huffman coding. It counts how often each of the 256 possible byte values occurs in the input and builds a Huffman tree from those frequencies.

## The `.huff` format

An archive contains the following fields in order:

- The four-byte magic number `HUFF`
- The format version, flags, padding bit count, and a reserved byte
- The original file size in bytes
- The number of distinct byte values in the input
- The frequency table
- The compressed bitstream

The frequency table gives the decoder everything it needs to rebuild the Huffman tree.

## Build

Building Huff requires CMake 3.16 or later and a C++17 compiler. It uses only the C++ standard library and operating system APIs.


```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## Usage

Compress a file, inspect the archive, and restore the original data to a new file:

```bash
./build/huff compress input.bin input.huff
./build/huff info input.huff
./build/huff decompress input.huff output.bin
```

### Command reference

```text
huff compress <input_file> <output_file>
huff decompress <input_file> <output_file> [--max-output-bytes N]
huff info <input_file>
huff --help
huff --version
```

Huff writes to a temporary directory alongside the destination. The finished file appears at the requested path only if that name is still available. Choose an output directory where you control who can create, rename, or remove files. On Unix, Huff grants read and write permissions only to the owner of the output file.

Decompression defaults to **256 MiB of output per archive**. Before extracting a larger file, use `huff info` to check its declared size. Set `--max-output-bytes` to the number of bytes you are willing to write. For example, `--max-output-bytes 536870912` allows up to 512 MiB. A limit of zero permits only empty output.

The `info` command checks the archive header, frequency table, and expected bitstream length. Decompression also checks that the decoded symbols match the frequency table and that the padding bits are zero. Format v1 has no checksum or signature, so changes that preserve symbol counts and bitstream length can pass these checks. To verify an exact copy, compare the hash of the restored file with a trusted hash of the original.

## Verification

Run the CLI tests with Python 3 from the repository root:

```bash
python3 tests/test_cli.py ./build/huff
```

To check a round trip manually, compress a file, decompress it, and compare the two byte for byte:

```bash
./build/huff compress CMakeLists.txt /tmp/CMakeLists.huff
./build/huff decompress /tmp/CMakeLists.huff /tmp/CMakeLists.restored
cmp CMakeLists.txt /tmp/CMakeLists.restored
```

If the files are identical, `cmp` exits successfully without printing anything.

## Source layout

- `src/Cli.cpp` parses commands and prints results.
- `src/FrequencyAnalysis.cpp` counts byte frequencies.
- `src/HuffmanTree.cpp` builds the Huffman tree and generates the codes.
- `src/FileFormat.cpp` reads, writes, and validates archive metadata.
- `src/Compressor.cpp` handles compression.
- `src/Decompressor.cpp` handles decompression.


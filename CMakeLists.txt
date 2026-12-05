cmake_minimum_required(VERSION 3.16)

project(huff VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

function(huff_enable_warnings target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(hufflib
    src/ArchiveInfo.cpp
    src/BitReader.cpp
    src/BitWriter.cpp
    src/Cli.cpp
    src/Compressor.cpp
    src/Decompressor.cpp
    src/FileFormat.cpp
    src/FrequencyAnalysis.cpp
    src/HuffmanTree.cpp
    src/PathUtils.cpp
    src/PendingOutput.cpp
)

target_include_directories(hufflib
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)

target_compile_features(hufflib PUBLIC cxx_std_17)
target_compile_definitions(hufflib PUBLIC HUFF_VERSION="${PROJECT_VERSION}")
huff_enable_warnings(hufflib)

add_executable(huff
    src/main.cpp
)

target_link_libraries(huff PRIVATE hufflib)
huff_enable_warnings(huff)

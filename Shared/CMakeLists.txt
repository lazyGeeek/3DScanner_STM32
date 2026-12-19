# Scanner shared code: the wire protocol, GY-86 conversions and the navigation
# filter. Plain C99, built into the firmware and into the Visualizer.

cmake_minimum_required(VERSION 3.22)

project(ScannerShared LANGUAGES C)

add_library(ScannerShared STATIC
    src/protocol.c
    src/sensors.c
    src/navigation.c)
add_library(Scanner::Shared ALIAS ScannerShared)

target_include_directories(ScannerShared PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
set_target_properties(ScannerShared PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON)

if(NOT MSVC)
    target_compile_options(ScannerShared PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wdouble-promotion)
    if(SCANNER_SHARED_WERROR)
        target_compile_options(ScannerShared PRIVATE -Werror)
    endif()
    target_link_libraries(ScannerShared PUBLIC m)
endif()

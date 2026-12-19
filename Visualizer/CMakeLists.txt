cmake_minimum_required(VERSION 3.27)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Must run before project(), which is where CMake detects the compiler.
include(CheckTools)
check_build_tools()

project(Visualizer LANGUAGES C CXX)

check_compiler()

# ---- Options -----------------------------------------------------------------
# Normally set by the presets in CMakePresets.json.

option(BUILD_TESTING "Build the unit tests" OFF)
option(ENABLE_ASAN "Build with ASan and UBSan" OFF)
option(ENABLE_TSAN "Build with TSan" OFF)
option(ENABLE_COVERAGE "Build with coverage instrumentation" OFF)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ---- Global settings ---------------------------------------------------------

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

include(OutputDirectories)
include(ProjectOptions)
include(ThirdParty)

# ---- Targets -----------------------------------------------------------------

file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS "src/*.cpp")
file(GLOB_RECURSE PROJECT_HEADERS CONFIGURE_DEPENDS
    "include/*.hpp" "include/*.h" "include/*.inl")
list(REMOVE_ITEM PROJECT_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")
if(NOT PROJECT_SOURCES)
    message(FATAL_ERROR "Add at least one .cpp file to src/ besides main.cpp.")
endif()

# All code except main() is in a library, so the application and the unit tests
# can both link to it.
add_library(VisualizerLib STATIC ${PROJECT_SOURCES} ${PROJECT_HEADERS})
target_include_directories(VisualizerLib PUBLIC "include")
set_project_options(VisualizerLib)
link_thirdparty(VisualizerLib)

add_executable(Visualizer "src/main.cpp")
target_link_libraries(Visualizer PRIVATE VisualizerLib)
set_project_options(Visualizer)

# Shaders next to the executable (resources/ in the output folder).
file(GLOB_RECURSE PROJECT_RESOURCES CONFIGURE_DEPENDS "resources/*")
add_custom_command(TARGET Visualizer POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/resources" "$<TARGET_FILE_DIR:Visualizer>/resources"
    VERBATIM)
target_sources(Visualizer PRIVATE ${PROJECT_RESOURCES})
set_source_files_properties(${PROJECT_RESOURCES} PROPERTIES HEADER_FILE_ONLY ON)

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}"
    FILES ${PROJECT_SOURCES} ${PROJECT_HEADERS} ${PROJECT_RESOURCES})

# ---- Tests -------------------------------------------------------------------

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

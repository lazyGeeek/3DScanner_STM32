# Third-party code: the submodules in external/ and the shared C library.
#
#   external/Window  SDL3 window (branch SDL3); builds SDL3 into its thirdparty/
#   external/UI      ImGui UI on the SDL3 platform with the OpenGL renderer
#   external/OpenGL  OpenGL wrapper (GLEW, glm, stb in its thirdparty/)
#   ../Shared        protocol, sensor conversions and navigation (C99)
#
# thirdparty/build_dependencies.py prepares all three submodules.

set(VISUALIZER_EXTERNAL_DIR "${CMAKE_SOURCE_DIR}/external")

foreach(module IN ITEMS Window UI OpenGL)
    if(NOT EXISTS "${VISUALIZER_EXTERNAL_DIR}/${module}/CMakeLists.txt")
        message(FATAL_ERROR
            "The ${module} submodule is missing. Run "
            "'git submodule update --init --recursive' from the repository root.")
    endif()
endforeach()

if(NOT EXISTS "${VISUALIZER_EXTERNAL_DIR}/OpenGL/thirdparty/include/GL/glew.h"
        OR NOT EXISTS "${VISUALIZER_EXTERNAL_DIR}/UI/thirdparty/include/imgui/imgui.h")
    message(FATAL_ERROR
        "Third-party dependencies are missing. Run "
        "'python3 thirdparty/build_dependencies.py' from the Visualizer folder first.")
endif()

find_package(Threads REQUIRED)

# ---- Window and UI -------------------------------------------------------------
# Window defines SDL3::SDL3 (its bundled build), which UI then uses too, so the
# window and ImGui share one SDL.

set(WINDOW_USE_VULKAN OFF CACHE BOOL "" FORCE)
add_subdirectory("${VISUALIZER_EXTERNAL_DIR}/Window" external/Window)

set(UI_USE_VULKAN OFF CACHE BOOL "" FORCE)
set(UI_PLATFORM "SDL3" CACHE STRING "" FORCE)
add_subdirectory("${VISUALIZER_EXTERNAL_DIR}/UI" external/UI)

# ---- OpenGL ----------------------------------------------------------------------
# The OpenGL project copies its runtime files to CMAKE_RUNTIME_OUTPUT_DIRECTORY
# at configure time, which cannot expand $<CONFIG>. Give it a plain folder, then
# put its library with ours and add the include folders it keeps private.

set(visualizer_runtime_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
set(visualizer_library_dir "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
set(visualizer_archive_dir "${CMAKE_ARCHIVE_OUTPUT_DIRECTORY}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/external/OpenGL-runtime")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/external/OpenGL-runtime")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/external/OpenGL-runtime")
add_subdirectory("${VISUALIZER_EXTERNAL_DIR}/OpenGL" external/OpenGL)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${visualizer_runtime_dir}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${visualizer_library_dir}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${visualizer_archive_dir}")

set_target_properties(OpenGL PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${visualizer_runtime_dir}"
    LIBRARY_OUTPUT_DIRECTORY "${visualizer_library_dir}"
    ARCHIVE_OUTPUT_DIRECTORY "${visualizer_archive_dir}")
# GLEW's header would include GLU, which nothing here uses.
target_compile_definitions(OpenGL PUBLIC GLEW_NO_GLU)
target_include_directories(OpenGL SYSTEM PUBLIC
    "${VISUALIZER_EXTERNAL_DIR}/OpenGL/include"
    "${VISUALIZER_EXTERNAL_DIR}/OpenGL/thirdparty/include")

file(GLOB VISUALIZER_GLEW_RUNTIME_FILES
    "${VISUALIZER_EXTERNAL_DIR}/OpenGL/thirdparty/bins/*")

# ---- Shared C code --------------------------------------------------------------

add_subdirectory("${CMAKE_SOURCE_DIR}/../Shared" external/Shared)
if(NOT MSVC)
    target_compile_options(ScannerShared PRIVATE -Werror ${INSTRUMENTATION_FLAGS})
endif()

# ---- Linking ---------------------------------------------------------------------

function(link_thirdparty target)
    target_link_libraries(${target} PUBLIC
        Window::Window UI::UI OpenGL Scanner::Shared Threads::Threads)

    if(WIN32)
        target_link_libraries(${target} PUBLIC ws2_32)
    endif()

    # GLEW next to the binaries, like SDL3 (copied by Window).
    if(VISUALIZER_GLEW_RUNTIME_FILES)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                ${VISUALIZER_GLEW_RUNTIME_FILES} "$<TARGET_FILE_DIR:${target}>"
            VERBATIM)
    endif()
endfunction()

# puzzlefighter - ReXGlue Recompiled Project
#
# SDK boilerplate lives in generated/rexglue.cmake.

cmake_minimum_required(VERSION 3.25)
project(puzzlefighter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(generated/rexglue.cmake)

# Sources
set(PUZZLEFIGHTER_SOURCES
    src/main.cpp
    src/title_exit.cpp
    src/local_profiles.cpp
)

if(WIN32)
    add_executable(puzzlefighter WIN32 ${PUZZLEFIGHTER_SOURCES})
else()
    add_executable(puzzlefighter ${PUZZLEFIGHTER_SOURCES})
endif()

# Stage the Xenos GPU emulation plugin next to the executable. It is loaded at
# runtime (never linked), so TARGET_RUNTIME_DLLS misses it. Select it at launch
# with --gpu_plugin xenos.
rexglue_setup_target(puzzlefighter GPU_PLUGINS xenos)

# Linux: the SDK gives the executable an $ORIGIN rpath but, unlike on Windows
# and macOS, does not copy its shared runtime libraries next to it, so the
# binary fails to start with "librexruntime.so: cannot open shared object
# file". Stage them here. Target names differ between an installed SDK import
# and an in-tree (REXSDK_DIR) build.
if(UNIX AND NOT APPLE)
    foreach(_pf_runtime_lib rex::runtime rexruntime rex::TracyClient TracyClient)
        if(TARGET ${_pf_runtime_lib})
            get_target_property(_pf_lib_type ${_pf_runtime_lib} TYPE)
            if(_pf_lib_type STREQUAL "SHARED_LIBRARY")
                add_custom_command(TARGET puzzlefighter POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        $<TARGET_FILE:${_pf_runtime_lib}>
                        $<TARGET_FILE_DIR:puzzlefighter>
                    VERBATIM
                )
            endif()
        endif()
    endforeach()
endif()

# Package extractor: unpacks the game's Xbox 360 content package into the
# folder the manifest reads from. It does not depend on codegen, so it builds
# before the game data exists:
#   cmake --build <build dir> --target extract_package
add_executable(extract_package EXCLUDE_FROM_ALL tools/extract_package.cpp)
target_link_libraries(extract_package PRIVATE rex::runtime)

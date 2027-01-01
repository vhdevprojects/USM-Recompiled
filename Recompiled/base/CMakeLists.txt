cmake_minimum_required(VERSION 3.12)

include(FetchContent)

find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM)
    message(STATUS "Found ccache: ${CCACHE_PROGRAM}")
    set(CMAKE_C_COMPILER_LAUNCHER   "${CCACHE_PROGRAM}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
endif()

option(USM_USE_CLANG_XWIN "Cross-compile with clang-cl + xwin instead of mingw" OFF)

if(USM_USE_CLANG_XWIN)
    set(CMAKE_SYSTEM_NAME Windows)
    set(CMAKE_SYSTEM_PROCESSOR x86)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
else()
    include(cmake/i686-pc-mingw32.cmake)

    set(CMAKE_C_FLAGS ${CMAKE_C_FLAGS} "-static -std=gnu11 -g")

    set(CMAKE_CXX_FLAGS ${CMAKE_CXX_FLAGS}
        "-fomit-frame-pointer -m32 -fno-asynchronous-unwind-tables -masm=intel -static -g")
endif()


set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(USM_USE_CLANG_XWIN)
    list(APPEND flags
        "/W4"
        "/permissive-"
        "-Wno-non-pod-varargs")
else()
    list(APPEND flags
        "-Wall"
        "-Wextra"
        "-pedantic"
        "-Werror"
        "-Wcast-align"
        "-Wcast-qual"
        "-Wzero-as-null-pointer-constant"
        #"-Wconversion"
        "-Wctor-dtor-privacy"
        "-Wduplicated-branches"
        "-Wduplicated-cond"
        "-Wextra-semi"
        "-Wfloat-equal"
        #"-Weffc++"
        "-Wlogical-op"
        "-Wnon-virtual-dtor"
        #"-Wold-style-cast"
        "-Woverloaded-virtual"
        "-Wredundant-decls"
        #"-Wsign-conversion"
        "-Wsign-promo"
        "-Wshift-negative-value"
        "-Wno-invalid-offsetof"
        "-Wno-deprecated")
endif()

project(USM-dev)

if(MINGW)
    set(CMAKE_SHARED_LIBRARY_PREFIX "")
    set(CMAKE_STATIC_LIBRARY_PREFIX "")
    set(CMAKE_SHARED_MODULE_PREFIX "")
endif()

option(USE_GLM "description" OFF)
option(USE_FSTREAM "" OFF)

option(CHECK_STRUCT_SIZES "" ON)

if(CHECK_STRUCT_SIZES)
    add_compile_definitions(CHECK_STRUCT_SIZES)
endif()

option(SETUP_STANDALONE_SYSTEM "" OFF)
if(SETUP_STANDALONE_SYSTEM)
    add_compile_definitions(SETUP_STANDALONE_SYSTEM)
endif()

add_compile_definitions(CINTERFACE)

# assert() logs and carries on, see src/compat/assert.h
include_directories(BEFORE "src/compat")

if(USE_GLM)
    add_compile_definitions(USE_GLM)
    add_subdirectory(third_party/glm)
endif()

option(TARGET_XBOX "" OFF)
if (TARGET_XBOX)
    add_compile_definitions(TARGET_XBOX)
endif()

add_library(utility src/utility/trace.cpp)
target_include_directories(utility PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/utility>)

add_library(variables src/variables/variables.cpp)
target_include_directories(variables PUBLIC "src/variables")
target_link_libraries(variables PUBLIC utility)

file(GLOB_RECURSE SRC_TX "./src/tx/src/*.cpp" "./src/tx/src/*.h")
add_library(tx ${SRC_TX})
target_compile_options(tx
    PRIVATE
      ${flags}
  )
target_include_directories(tx INTERFACE "./src/tx/src/")
target_include_directories(tx PUBLIC "include" "src")
target_link_libraries(tx PUBLIC utility variables)

if (TARGET_XBOX)
    set(MASH_SRC "./src/mash/xbox/src/mash_info_struct.cpp")
    set(MASH_INCLUDE_DIR "./src/mash/xbox/include/")
else()
    set(MASH_SRC "./src/mash/pc/src/mash_info_struct.cpp")
    set(MASH_INCLUDE_DIR "./src/mash/pc/include/")
endif()

file(GLOB SRC "./src/*.cpp" "./src/*.h")

file(GLOB_RECURSE SRC_SUBSYSTEMS
    "./src/base/source/*.cpp"
    "./src/pedanimtype/*.cpp"
    "./src/nalcomp/*.cpp"
    "./src/panels/nalpanel/*.cpp"
    "./src/nsl/src/nsl/*.cpp"
    "./src/nal/source/common/*.cpp"
    "./src/nal/samples/spiderman/*.cpp"
    "./src/chuck/vm/*.cpp"
    "./src/nfl/src/*.cpp"
    "./src/nfl/src/*.h"
    "./src/ngl/src/dx/*.cpp"
    "./src/ngl/shaders/*.cpp"
    "./src/physics/source/*.cpp"
    "./src/modern/*.cpp"
    "./src/modapi/*.cpp"
    "./src/ngl/src/*.cpp"
    "./src/charanimtype/*.cpp"
)

add_library(usm STATIC ${SRC} ${MASH_SRC} ${SRC_SUBSYSTEMS})
target_compile_options(usm
    PRIVATE
    ${flags}
)

# The rest of the project is built without optimization, because the reconstructed code was never tested with it. Our own
# modules run for every draw call and are checked: hooks with inline assembler are "naked" and noipa, and memory of the
# game is read through pointers of other types (no strict aliasing).
option(USM_OPTIMIZE_MODERN "Optimize src/modern" ON)
if(NOT USM_USE_CLANG_XWIN)
    set(SAFE_OPTIMIZATION
        -O2 -fno-strict-aliasing -fno-delete-null-pointer-checks -fwrapv -fno-lifetime-dse)
    if(USM_OPTIMIZE_MODERN)
        file(GLOB SRC_MODERN "./src/modern/*.cpp")
        set_source_files_properties(${SRC_MODERN} PROPERTIES COMPILE_OPTIONS "${SAFE_OPTIMIZATION}")
        # Real float and double arithmetic: the x87 unit of the game runs in single precision. Callers inside the game
        # align the stack to 4 bytes only.
        foreach(file look.cpp look_scene.cpp look_temporal.cpp look_hdr.cpp hidden.cpp city_boxes.cpp daytime.cpp)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/modern/${file}" APPEND PROPERTY COMPILE_OPTIONS
                -msse2 -mfpmath=sse -mincoming-stack-boundary=2)
        endforeach()
    endif()
endif()
target_include_directories(usm PUBLIC
    "include"
    "src"
    ${MASH_INCLUDE_DIR}
    "./src/base/include/"
    "./src/pedanimtype/"
    "./src/nalcomp/"
    "./src/panels/nalpanel/"
    "./src/nsl/src/nsl/"
    "./src/nal/include/common/"
    "./src/nal/samples/spiderman/"
    "./src/chuck/vm/"
    "./src/nfl/src/"
    "./src/ngl/include/dx"
    "./src/ngl/include/"
    "./src/ngl/shaders"
    "./src/charanimtype/"
    "./src/physics/include/"
)

if(NOT SETUP_STANDALONE_SYSTEM)
    # Import library for the heap functions of the C runtime used by the game.
    find_program(DLLTOOL_EXECUTABLE NAMES ${TOOLCHAIN_PREFIX}-dlltool dlltool llvm-dlltool REQUIRED)
    set(GAME_CRT_HEAP_LIB "${CMAKE_CURRENT_BINARY_DIR}/libgame_crt_heap.a")
    add_custom_command(
        OUTPUT "${GAME_CRT_HEAP_LIB}"
        COMMAND ${DLLTOOL_EXECUTABLE} -k -d "${CMAKE_CURRENT_SOURCE_DIR}/game_crt_heap.def" -l "${GAME_CRT_HEAP_LIB}"
        DEPENDS game_crt_heap.def
        VERBATIM)
    add_custom_target(game_crt_heap_lib DEPENDS "${GAME_CRT_HEAP_LIB}")

    add_library(binkw32 SHARED main.cpp patches.cpp game_crt_heap.cpp exports.def)
    add_dependencies(binkw32 game_crt_heap_lib)
    target_compile_options(binkw32
        PRIVATE
        ${flags}
    )
    target_link_libraries(binkw32 PUBLIC dxerr8 usm "${GAME_CRT_HEAP_LIB}")

    # Mark of this state of the base. A mod in C++ that uses functions out of exports.def (as the mod Remastered) only fits the base
    # it was built for: it carries the same mark in "base_abi" of its mod.json. Mods that only use usm_mod_api.h do not need it.
    file(GLOB ABI_FILES CONFIGURE_DEPENDS "src/*.h" "src/modern/*.h" "src/modapi/*.h" exports.def)
    set(ABI_TEXT "")
    foreach(file ${ABI_FILES})
        file(SHA256 "${file}" hash)
        string(APPEND ABI_TEXT "${hash}")
    endforeach()
    string(SHA256 USM_BASE_ABI "${ABI_TEXT}")
    string(SUBSTRING "${USM_BASE_ABI}" 0 12 USM_BASE_ABI)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/modapi/mod_loader.cpp" APPEND PROPERTY COMPILE_DEFINITIONS "USM_BASE_ABI=\"${USM_BASE_ABI}\"")
    file(WRITE "${CMAKE_BINARY_DIR}/base_abi.txt" "${USM_BASE_ABI}")

    # Template for mods in C: only the interface
    add_library(template_mod SHARED template_mod/template_mod.c)
    target_include_directories(template_mod PRIVATE src/modapi)
endif()

target_link_directories(usm PUBLIC ${CMAKE_FIND_ROOT_PATH}/include)
target_link_directories(usm PUBLIC ${CMAKE_FIND_ROOT_PATH}/lib)
target_link_libraries(usm PUBLIC utility variables tx)
target_link_libraries(usm PUBLIC winmm psapi d3d9 d3dx9 dinput8 dxguid dsound hid setupapi gdi32)

if(USE_GLM)
    FetchContent_Declare(
        glm
        SYSTEM
        GIT_REPOSITORY https://github.com/g-truc/glm
        GIT_TAG        1.0.3
        GIT_SHALLOW    1
    )

    FetchContent_MakeAvailable(glm)

    target_link_libraries(usm PUBLIC glm::glm)
endif()


option(ENABLE_TESTS "" ON)
if(ENABLE_TESTS)
    include(CTest)
    enable_testing()
    add_subdirectory(test)
endif()

find_program(DOCKER_EXECUTABLE docker)
if(DOCKER_EXECUTABLE)
    add_custom_target(check-format
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_format.sh
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        USES_TERMINAL
        VERBATIM)
endif()

if(NOT SETUP_STANDALONE_SYSTEM)
    set(GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../Ultimate Spider-Man")
    set(ORIGINAL_BINK "${GAME_DIR}/binkw32_.dll")

    if(EXISTS "${GAME_DIR}/")
        if(NOT EXISTS "${ORIGINAL_BINK}")
            message(WARNING "Original binkw32.dll (named as binkw32_.dll) not found in game directory: ${GAME_DIR}")
        else()
            add_custom_command(TARGET binkw32 POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy
                    "$<TARGET_FILE:binkw32>"
                    "${GAME_DIR}/binkw32.dll"
                COMMAND_EXPAND_LISTS
            )
        endif()
    endif()
endif()

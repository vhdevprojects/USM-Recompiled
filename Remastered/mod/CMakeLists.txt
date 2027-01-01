# The mod "Remastered": remastered.dll (32 bit, translated on the player's PC). Built against the SDK of the project Recompiled, which
# stands in the folder sdk: headers and import library of the base. No source file of the base is compiled here except the small
# game_crt_heap.cpp. The DLL only fits the base with the same mark (sdk/sdk.json: base_abi).
cmake_minimum_required(VERSION 3.12)
set(SDK "${CMAKE_CURRENT_SOURCE_DIR}/../sdk" CACHE PATH "SDK of Recompiled")
include("${SDK}/base/cmake/i686-pc-mingw32.cmake")
project(remastered CXX)
set(CMAKE_SHARED_LIBRARY_PREFIX "")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# the same switches as the base: classes of the game must look the same on both sides
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fomit-frame-pointer -m32 -fno-asynchronous-unwind-tables -masm=intel -static -g")
add_compile_definitions(CINTERFACE CHECK_STRUCT_SIZES)

find_program(DLLTOOL_EXECUTABLE NAMES ${TOOLCHAIN_PREFIX}-dlltool dlltool REQUIRED)
set(GAME_CRT_HEAP_LIB "${CMAKE_CURRENT_BINARY_DIR}/libgame_crt_heap.a")
add_custom_command(OUTPUT "${GAME_CRT_HEAP_LIB}" COMMAND ${DLLTOOL_EXECUTABLE} -k -d "${SDK}/base/game_crt_heap.def" -l "${GAME_CRT_HEAP_LIB}" DEPENDS "${SDK}/base/game_crt_heap.def" VERBATIM)
add_custom_target(game_crt_heap_lib DEPENDS "${GAME_CRT_HEAP_LIB}")

file(GLOB SOURCES CONFIGURE_DEPENDS "src/start/*.cpp" "src/modern/*.cpp")
add_library(remastered SHARED ${SOURCES} "${SDK}/base/game_crt_heap.cpp")
add_dependencies(remastered game_crt_heap_lib)
target_compile_options(remastered PRIVATE -Wall -Wextra -pedantic -Werror -Wcast-align -Wcast-qual -Wzero-as-null-pointer-constant -Wctor-dtor-privacy
    -Wduplicated-branches -Wduplicated-cond -Wextra-semi -Wfloat-equal -Wlogical-op -Wnon-virtual-dtor -Woverloaded-virtual -Wredundant-decls -Wsign-promo
    -Wshift-negative-value -Wno-invalid-offsetof -Wno-deprecated
    # hooks with inline assembler are "naked", memory of the game is read through pointers of other types
    -O2 -fno-strict-aliasing -fno-delete-null-pointer-checks -fwrapv -fno-lifetime-dse)
# Real float and double arithmetic: the x87 unit of the game runs in single precision. Callers inside the game align the stack to 4 bytes only
foreach(file look.cpp look_scene.cpp look_temporal.cpp look_hdr.cpp hidden.cpp city_boxes.cpp daytime.cpp)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/modern/${file}" APPEND PROPERTY COMPILE_OPTIONS -msse2 -mfpmath=sse -mincoming-stack-boundary=2)
endforeach()
target_include_directories(remastered BEFORE PRIVATE "${SDK}/base/src/compat")
# modern first: controller.h and camera.h are there and in src
target_include_directories(remastered PRIVATE src/modern "${SDK}/base/src/modern" src src/start "${SDK}/base/include" "${SDK}/base/src" "${SDK}/base/src/mash/pc/include" "${SDK}/base/src/tx/src"
    "${SDK}/base/src/utility" "${SDK}/base/src/variables" "${SDK}/base/src/base/include" "${SDK}/base/src/pedanimtype" "${SDK}/base/src/nalcomp"
    "${SDK}/base/src/panels/nalpanel" "${SDK}/base/src/nsl/src/nsl" "${SDK}/base/src/nal/include/common" "${SDK}/base/src/nal/samples/spiderman"
    "${SDK}/base/src/chuck/vm" "${SDK}/base/src/nfl/src" "${SDK}/base/src/ngl/include/dx" "${SDK}/base/src/ngl/include" "${SDK}/base/src/ngl/shaders"
    "${SDK}/base/src/charanimtype" "${SDK}/base/src/physics/include")
# Only the import library of the base: its modules and the classes of OpenUSM exist once, in binkw32.dll. What is not in exports.def of
# the base is an error of the linker and not a silent double with its own variables.
target_link_libraries(remastered PRIVATE "${SDK}/lib/libbinkw32.dll.a" "${GAME_CRT_HEAP_LIB}" winmm psapi d3d9 d3dx9 dxguid gdi32)
target_link_options(remastered PRIVATE -Wl,-Map,remastered.map)

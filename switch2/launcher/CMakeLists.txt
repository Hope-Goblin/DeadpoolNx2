# deadpool-nx-sw2.nro, the Homebrew Menu's entry: installs the player's game, and starts the program. No game code in it.
#   cmake -S switch2/launcher -B out/launcher -G Ninja -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/libounce/cmake/Switch2.cmake
#   ninja -C out/launcher        # out/launcher/deadpool-nx-sw2.nro
cmake_minimum_required(VERSION 3.20)
project(deadpool_launcher C CXX ASM)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION" DP_VERSION LIMIT_COUNT 1)      # BanhMi93P's, and ours after nx2.
add_executable(launcher main.cpp canvas.cpp scenery.cpp disc.cpp fonts.S)
set_source_files_properties(canvas.cpp scenery.cpp main.cpp PROPERTIES COMPILE_OPTIONS "-O3")
set_source_files_properties(fonts.S PROPERTIES COMPILE_OPTIONS "-Wa,-I${CMAKE_CURRENT_SOURCE_DIR}"
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/fonts/ChakraPetch-Bold.ttf;${CMAKE_CURRENT_SOURCE_DIR}/../../app/katamari_switch.toml")
target_compile_definitions(launcher PRIVATE DP_VERSION="${DP_VERSION}")
target_compile_options(launcher PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
target_link_options(launcher PRIVATE "LINKER:--gc-sections")
nx_generate_nacp(OUTPUT "${CMAKE_BINARY_DIR}/deadpool-nx-sw2.nacp" NAME "Deadpool (unofficial port)" AUTHOR "HopeGoblin" VERSION "${DP_VERSION}")
nx_create_nro(launcher OUTPUT "${CMAKE_BINARY_DIR}/deadpool-nx-sw2.nro" NACP "${CMAKE_BINARY_DIR}/deadpool-nx-sw2.nacp" ICON "${CMAKE_CURRENT_SOURCE_DIR}/../icon.jpg")

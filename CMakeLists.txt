cmake_minimum_required(VERSION 3.16)

project(TankArena C)

find_package(SDL3 REQUIRED CONFIG)

# The DOS files that were replaced by src/port are not compiled:
# the assembly (*.s), the inline assembly and the Allegro sound setup.

file(GLOB TANK_SOURCES
  src/game/*.c
  src/world/*.c
  src/tanks/*.c
  src/objects/*.c
  src/data/*.c
  src/check/*.c
  src/edit/*.c
  src/setup/setup.c
  src/graph/fli.c
  src/graph/grab.c
  src/graph/graph.c
  src/graph/palette.c
  src/hardware/sound.c
  src/port/*.c)

list(REMOVE_ITEM TANK_SOURCES ${CMAKE_SOURCE_DIR}/src/edit/mouse.c)

add_executable(tank ${TANK_SOURCES})

target_include_directories(tank PRIVATE src/include src/port src/port/compat)
target_link_libraries(tank PRIVATE SDL3::SDL3 m)

# The phone controller uses the network. Build with MinGW-w64 on Windows,
# the code is written for gcc and clang.

if(WIN32)
  target_link_libraries(tank PRIVATE ws2_32 iphlpapi)
  target_link_options(tank PRIVATE -static-libgcc)
endif()

# The game was written for a compiler where char is signed.

target_compile_options(tank PRIVATE -fsigned-char -fno-strict-aliasing -fwrapv
  -Wall -Wno-unused-variable -Wno-unused-but-set-variable -Wno-parentheses
  -Wno-pointer-sign -Wno-char-subscripts -Wno-dangling-else -Wno-misleading-indentation -Wno-deprecated-declarations)

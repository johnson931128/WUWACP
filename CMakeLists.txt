
cmake_minimum_required(VERSION 3.20)

project(WUWACP LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Emulator core library
add_library(wuwacp_core
    src/cpu/csr.cpp
    src/cpu/decoder.cpp
    src/cpu/executor.cpp
    src/cpu/hart.cpp
    src/devices/uart.cpp
    src/elf_loader.cpp
    src/cpu/trap.cpp
    src/memory/ram.cpp
    src/direct_boot.cpp
    src/memory/mmu.cpp
    src/devices/timer.cpp
    src/devices/plic.cpp
    src/devices/virtio_block.cpp
    src/cpu/pmp.cpp
    src/devices/clint.cpp
    src/memory/rom.cpp
    src/device_tree.cpp
    src/machine.cpp
    src/memory/physical_bus.cpp
)

target_include_directories(wuwacp_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Main executable
add_executable(wuwacp
    src/main.cpp
)

target_link_libraries(wuwacp
    PRIVATE wuwacp_core
)

add_executable(wuwacp_workbench src/workbench/main.cpp)
target_link_libraries(wuwacp_workbench PRIVATE wuwacp_core)

# Hardware checks are explicit targets, never part of the normal build.
add_subdirectory(tests EXCLUDE_FROM_ALL)

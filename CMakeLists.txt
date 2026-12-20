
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

option(WUWACP_BUILD_TESTS "Build standalone checks" ON)
if(WUWACP_BUILD_TESTS)
    add_executable(mmu_check tests/mmu.cpp)
    target_link_libraries(mmu_check PRIVATE wuwacp_core)
    add_executable(timer_check tests/timer.cpp)
    target_link_libraries(timer_check PRIVATE wuwacp_core)
    add_executable(plic_check tests/plic.cpp)
    target_link_libraries(plic_check PRIVATE wuwacp_core)
    add_executable(block_check tests/block.cpp)
    target_link_libraries(block_check PRIVATE wuwacp_core)
    add_executable(privilege_check tests/privilege.cpp)
    target_link_libraries(privilege_check PRIVATE wuwacp_core)
endif()

# Unit tests
enable_testing()

add_executable(cpu_state_test
    tests/cpu_state_test.cpp
)

target_link_libraries(cpu_state_test
    PRIVATE wuwacp_core
)

add_test(
    NAME cpu_state
    COMMAND cpu_state_test
)

add_executable(decoder_test
    tests/decoder_test.cpp
)

target_link_libraries(decoder_test
    PRIVATE wuwacp_core
)

add_test(
    NAME decoder
    COMMAND decoder_test
)

add_executable(cpu_execute_test
    tests/cpu_execute_test.cpp
)

target_link_libraries(cpu_execute_test
    PRIVATE wuwacp_core
)

add_test(
    NAME cpu_execute
    COMMAND cpu_execute_test
)

add_executable(csr_test
    tests/csr_test.cpp
)

target_link_libraries(csr_test
    PRIVATE wuwacp_core
)

add_test(
    NAME csr
    COMMAND csr_test
)

add_executable(physical_bus_test tests/physical_bus_test.cpp)
target_link_libraries(physical_bus_test PRIVATE wuwacp_core)
add_test(NAME physical_bus COMMAND physical_bus_test)

add_executable(machine_test tests/machine_test.cpp)
target_link_libraries(machine_test PRIVATE wuwacp_core)
add_test(NAME machine COMMAND machine_test)

# Local teaching workbench, separate from the full-system emulator entry point.
add_executable(wuwacp_workbench src/workbench/main.cpp)
target_link_libraries(wuwacp_workbench PRIVATE wuwacp_core)

find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME elf_cli
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/elf_cli_test.py"
                "$<TARGET_FILE:wuwacp>")
    add_test(NAME workbench_runner
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/workbench_runner_test.py"
                "$<TARGET_FILE:wuwacp_workbench>")

    add_test(NAME workbench_toolchain
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/workbench_toolchain_test.py"
                "$<TARGET_FILE:wuwacp_workbench>")
    set_tests_properties(workbench_toolchain PROPERTIES SKIP_RETURN_CODE 77)

    add_test(NAME workbench_gui
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/workbench_gui_test.py"
                "$<TARGET_FILE:wuwacp_workbench>")
    set_tests_properties(workbench_gui PROPERTIES SKIP_RETURN_CODE 77)
endif()

foreach(device IN ITEMS cpu csr privilege ram bus uart mmu timer plic block machine pmp clint rom)
    add_executable(bench_${device} runner.cpp ${device}.cpp)
    target_compile_definitions(bench_${device} PRIVATE DEVICE="${device}")
    target_link_libraries(bench_${device} PRIVATE wuwacp_core)
endforeach()

# Preserve existing focused tools as individually buildable executables.
foreach(name IN ITEMS cpu_state decoder cpu_execute csr physical_bus machine)
    add_executable(${name}_test ${name}_test.cpp)
    target_link_libraries(${name}_test PRIVATE wuwacp_core)
endforeach()

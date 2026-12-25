# Standalone hardware checks

Configure a Release build from the repository root. Select the target you
want to measure. No aggregate test or regression job is registered.

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --target bench_mmu
./build/release/tests/bench_mmu 10
```

Each executable accepts a positive repeat count (default 1). The steady-clock
measurement includes setup, validation and teardown for each run, including
file operations in the block check. It excludes compilation. A failed check
returns exit code 1 and reports its numbered source checkpoint. Invalid
arguments return 2. Use repeated runs for short checks. Times depend on the host.

| Target | Exercise |
| --- | --- |
| bench_rom | Six reset instructions, firmware ABI and write rejection |
| bench_pmp | CSR privilege, lock, priority, range and page-walk access |
| bench_clint | 32/64-bit clock accesses, timer and software pending bits |
| bench_cpu | RV64 add and branch loop, 100000 instructions per run |
| bench_csr | CSR instructions, read-only fault and retirement |
| bench_privilege | Direct CSR, exception delegation, xRET and SBI calls |
| bench_ram | Aligned transfers, byte order, DMA boundaries |
| bench_bus | Routing, overlap and full access bounds |
| bench_uart | RX interrupt, polling, TX and byte order |
| bench_mmu | Sv39 permissions, superpages, A/D and retry after a fault |
| bench_timer | Clock, priority, interrupt masks and guest SBI TIME/WFI |
| bench_plic | Priority tie, threshold, claim, level and completion |
| bench_block | Temporary raw disk, queue setup, read, write, FLUSH, bad DMA and reset |
| bench_machine | Guest UART echo, breakpoint and reset |

`guest_retired` counts completed guest instructions across runs. Direct calls
to hardware APIs contribute zero. A trap or waiting slot contributes zero.
The elapsed time is for the entire exercise, not the cost of one instruction.

## WUWAOS scheduling

Use Python 3, Clang/LLD with RV64 support, a local WUWAOS checkout with
`build/kernel.elf`, `build/kernel-disk.elf` and its disk tool. On Linux:

```sh
cmake --build build/release --target wuwacp
python3 tests/timeslice.py build/release/wuwacp ../WUWAOS
```

The script builds a small user ELF, installs it into a fresh temporary WUFS3
disk and measures a bounded 150 million slot run including boot and idle time.
It checks preemption, exit status, the guest scheduler and block diagnostics.
It does not edit WUWAOS sources or existing disks.

## Firmware mode

The [firmware guide](../docs/FIRMWARE.md) describes the individually selectable
`firmware.py` boot and missing-kernel exercises. Pass `--firmware PATH` to
`timeslice.py` to test preemption through real OpenSBI and the flash loader.

## Existing focused tools

The original C++ targets remain available individually under the build
directory's tests folder. Choose cpu_state_test, decoder_test, cpu_execute_test,
csr_test, physical_bus_test or machine_test. Python scripts can be run manually
against the corresponding CLI or workbench executable. No CTest invocation is needed.

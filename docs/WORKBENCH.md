# RV64 Assembly Workbench

The workbench is a local teaching front end for the existing single-hart
interpreter. It does not replace the QEMU virt / WUWAOS boot roadmap.

| Batch | Change | Acceptance |
| --- | --- | --- |
| 1 | Flat RAM, bounded execution, machine-code runner | A binary changes a0 to 42 on the first step; ebreak and out-of-bounds accesses are shown as guest traps. |
| 2 | GNU RV64 assembler, linker, and binary-image adapter | Real source, labels, code/data/BSS, and assembly errors are exercised through the runner. |
| 3 | Two-pane desktop app and usage docs | Assemble source, step it, see PC and register changes, run with an instruction limit, and reset. |

Guest memory is little-endian RAM at 0x80000000, 1 MiB. The flat program
starts at the base, and the top 64 KiB is reserved for stack space. The workbench
initializes sp to the top of RAM. This mode includes polled UART transmit and
receive MMIO. No firmware, syscalls, or ELF boot are provided here. Existing Hart semantics and the base executable remain unchanged.

## Run on Windows or Linux

The C++ runner builds with the project's normal CMake toolchain. The desktop
front end uses Python 3.10+ with Tkinter. Verify with
`python -m tkinter` (`python3 -m tkinter` on Linux). Install GNU RISC-V
binutils separately; on Debian/Ubuntu the tools are provided by
`binutils-riscv64-linux-gnu`, and some distributions package Tk as
`python3-tk`. On Windows, put the `bin` directory of a RISC-V GNU toolchain
on PATH, or pass a full prefix such as
`--tool-prefix "C:\path\to\bin\riscv64-unknown-elf-"`.

From the repository root:

```sh
cmake -S . -B build -G Ninja
cmake --build build --target wuwacp_workbench
python -m workbench.app
```

The default runner is `build/wuwacp_workbench` (`.exe` on Windows); use
`--runner PATH` for a different build directory or configuration.
The app can be launched without the cross-toolchain; **Assemble** reports
which setup is missing rather than running stale source.

1. Click **Assemble** to assemble, link, and load the source on the left.
2. Click **Step** to execute one instruction. The editor highlights the next
   source line when debug information is available. The right pane highlights
   registers that changed, shows the PC, and can inspect 16 bytes of RAM.
3. Click **Run** to retire at most 100,000 instructions per click. Use
   `ebreak` to stop at a breakpoint. **Reset** restores RAM and registers
   from the loaded image. Editing source disables stepping until rebuilt.

Use only trusted local assembly. GNU assembly directives can access files under
your account, and the workbench does not sandbox the host-side toolchain.
Guest code runs inside flat emulated RAM. It can transmit and receive through the teaching
UART, but cannot use Linux syscalls or boot WUWAOS. The existing `wuwacp` executable is
unchanged and still does not load ELF guests.

The lower-level `wuwacp_workbench IMAGE.bin` sends one JSON snapshot on startup,
then on each `step`, `run N`, or `reset` command. `memory HEXADDR` reads
16 bytes; `rx HEX` queues input bytes; `quit` exits.

## Try UART transmit

Copy [the UART example](../workbench/examples/uart_hello.s) into the editor,
then click **Assemble** and **Run**. The guest polls the line status register,
transmits `A`, then stops at its intentional `ebreak`. The **UART TX** pane
should show `A`.

## Try UART receive

Copy [the two-byte echo example](../workbench/examples/uart_echo.s) into the
editor and click **Assemble**. Type `BC` in **UART RX**, click **Send**,
then click **Run**. The guest reads the bytes in order, echoes `BC` in
**UART TX**, then stops at its intentional `ebreak`. With an empty queue it
polls until workbench **Run** reaches its instruction limit.

The RX field sends UTF-8 bytes without adding a newline. The teaching queue
holds 16 bytes; a send that would overflow is rejected without dropping or
partially accepting input. **Reset** clears queued RX and recorded TX.

| Guest byte access | Behavior |
| --- | --- |
| Read `0x10000005` | Read-only queue status: `0x60` when RX is empty or `0x61` when data is ready. |
| Read `0x10000000` | Take the oldest RX byte. An empty read returns zero in this teaching model; poll first. |
| Write `0x10000000` | The transmit register sends one byte to the workbench output log. |

The workbench bus uses the [QEMU virt UART0 address](https://github.com/qemu/qemu/blob/master/hw/riscv/virt.c).
The CPU only requests a memory access; address routing and UART behavior
are independent of the Hart. TX drains immediately in this teaching model.
UART interrupts, configurable FIFO modes, and baud timing are not modeled. Unsupported UART
register accesses, instruction fetches, and non-byte transfers fault.

Snapshots expose the newest 4 KiB of transmitted bytes as `uart_hex` and a
`uart_truncated` flag, plus `uart_rx_pending`. Use `rx 4243` to enqueue
the two bytes directly through the command stream.

## Regression checks

`ctest --test-dir build --output-on-failure` runs the core tests and, when
Python is available, the workbench runner test. The assembly integration
requires GNU RV64 binutils. The desktop integration additionally requires Tk
and a display (on headless Linux, run CTest under Xvfb). Missing optional
tools are reported as skipped. Set `WUWACP_GNU_PREFIX` to override the
tool prefix used by the integration tests.

Verified on Linux with GCC 14.2, GNU RISC-V binutils 2.44 and Tk under
Xvfb: all seven CTest suites passed, including the desktop workflow from
assembly through step, run, RAM inspection, UART transmit/receive, reset, and
invalid-source handling.
Native Windows execution has not been verified.

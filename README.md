<p align="center">
  <img src="docs/assets/wuwacp-logo.svg" width="112" height="112" alt="WUWACP processor logo">
</p>

<h1 align="center">WUWACP</h1>

<p align="center">
  <strong>A from-scratch RV64 emulator built in C++20</strong><br>
  Step through RISC-V assembly today. Work toward booting WUWAOS on a QEMU virt-compatible machine.
</p>

<p align="center">
  <a href="#quick-start">Quick start</a> ·
  <a href="docs/WORKBENCH.md">Workbench guide</a> ·
  <a href="docs/ARCHITECTURE.md">Architecture</a> ·
  <a href="docs/ROADMAP.md">Roadmap</a>
</p>

**WUWACP (WUWA Computing Platform)** models the architectural behavior of a RISC-V computer, not the timing of a specific processor. The same CPU core powers the desktop assembly workbench and will be used in the planned full-system emulator.

WUWACP 是從零實作的 RISC-V 64 位元模擬器。現在可以在桌面工作臺單步跑組語、看暫存器和記憶體；長期目標是不修改核心就能啟動 [WUWAOS](https://github.com/johnson931128/WUWAOS)。

## Quick start

### Run the bare-metal UART guest

Build with a C++20 compiler, CMake and Ninja. The repository includes a small linked [RV64 guest](tests/fixtures/hello.S).

```sh
cmake -S . -B build -G Ninja
cmake --build build
./build/wuwacp tests/fixtures/hello.elf
```

Expect `Hello World!` on stdout and a breakpoint diagnostic on stderr. The CLI accepts a static ELF up to 16 MiB with identity-mapped load segments in the 1 MiB RAM window. Use `--max-steps N` to change the default budget of 1,000,000 instructions and `--rx TEXT` to preload up to 16 UART bytes. Exit codes are 0 for a breakpoint, 1 for another guest trap, 2 for host/input errors and 3 for budget exhaustion. A breakpoint alone does not verify the guest output.

To rebuild the fixture from the repository root with Clang and LLD 18:

```sh
cd tests/fixtures
clang --target=riscv64-unknown-elf -march=rv64imac -mabi=lp64 -nostdlib -fuse-ld=lld -Wl,-T,hello.ld,-s,--build-id=none,-z,max-page-size=256 hello.S -o hello.elf
```

### Desktop workbench

For the desktop workbench, install a C++20 compiler, CMake, Ninja, Python 3.10+ with Tkinter, and **GNU RISC-V binutils**. The host compiler builds WUWACP; the RISC-V tools assemble and link the guest program. See the [setup guide](docs/WORKBENCH.md#run-on-windows-or-linux) for Windows/Linux details and custom tool paths.

From the repository root:

```sh
cmake -S . -B build -G Ninja
cmake --build build --target wuwacp_workbench
python -m workbench.app
```

Click **Assemble**, then **Step**. The built-in example changes `a0` from `0` to `0x2a` (42) on the first step. The editor highlights the next source line when available, and the right pane shows the PC, changed registers, and a 16-byte RAM view. **Run** is bounded to 100,000 instructions per click; **Reset** reloads the initial state.

![WUWACP on Linux after one step: the assembly editor marks the next instruction and the CPU pane highlights a0 = 0x2a.](docs/assets/wuwacp-workbench.png)

*Workbench on Linux after one step. In this example, the first instruction sets `a0` to `0x2a` (42).*

Try the [UART transmit example](docs/WORKBENCH.md#try-uart-transmit) or [poll for input and echo it back](docs/WORKBENCH.md#try-uart-receive).

## Direct kernel development

`./build/wuwacp --direct /path/to/kernel.elf --max-steps 13000000` uses the
128 MiB single-hart supervisor platform with a generated FDT and a development
SBI layer. This mode bypasses firmware. Budgets include trap attempts.

### Interactive WUWAOS shell

Use a **disposable copy** of a WUFS disk. The guest can change the supplied
raw image in place. The kernel is loaded separately from the disk.

```sh
./build/wuwacp --direct --console /path/to/kernel.elf --disk /path/to/copy.img
```

Press Ctrl+] to leave the console. For bounded execution omit `--console`,
set `--max-steps 150000000` and supply commands with `--rx` including LF.
Direct mode feeds queued input in FIFO-sized chunks. The budget includes idle
ticks. A bounded direct run ends with exit code 3. No OpenSBI image is executed.

## Current status

| Component | Status |
| --- | --- |
| RV64 CPU | Single-hart interpreter with RV64IMAC, Zicsr, Zifencei, and privileged CSRs. |
| Machine | The [core API](include/wuwacp/machine.hpp) runs flat images with one hart, a physical bus and 1 MiB RAM, or a 128 MiB direct platform. It supports bounded execution, trap inspection and reset. |
| Assembly workbench | Available. Runs local source through the interpreter and a shared physical bus that routes to RAM or polled UART TX/RX, with step, run, reset, and guest trap reporting. |
| Bare-metal CLI | Static RV64 ELF loading and UART Hello World verified. Direct WUWAOS shell verified separately. Firmware boot remains planned. |

## Architecture and next milestone

```text
Available:  RV64 source → GNU RISC-V binutils → workbench → Machine
                                                           └─ Hart → Bus → RAM / UART

Available:  guest ELF → wuwacp CLI → ELF loader → Machine → Hart → Bus → RAM / UART
```

Direct boot includes M/S/U state, trap routing, Sv39, virtual time, UART,
PLIC and one VirtIO block device. Phase 7 targets real OpenSBI firmware boot.
See the [architecture contract](docs/ARCHITECTURE.md) and [roadmap](docs/ROADMAP.md).

## Tests

```sh
cmake --build build
ctest --test-dir build --output-on-failure
```

- **Linux physical bus update:** 7 suites passed with GCC 14.2 and GNU RISC-V binutils 2.44, including the bus, runner and toolchain suites. The GUI suite was skipped because no working display was available; the earlier UART workbench passed it under Xvfb.
- **ELF CLI update:** Windows MinGW-W64 GCC 14.2 and WSL Ubuntu GCC 13.3 each passed eight suites including `machine`, `elf_cli` and `workbench_runner`. Toolchain and GUI tests skipped on both because GNU RISC-V binutils were unavailable.
- **QEMU:** a bare-metal UART reference ran on QEMU `virt`; WUWACP full-system boot and instruction-by-instruction differential checks remain unverified.

## References

[WUWAOS](https://github.com/johnson931128/WUWAOS) · [RISC-V specifications](https://docs.riscv.org/) · [QEMU virt](https://www.qemu.org/docs/master/system/riscv/virt.html) · [RISC-V SBI](https://github.com/riscv-non-isa/riscv-sbi-doc) · [Repository notes](docs/REPOSITORY_METADATA.md)

## License

WUWACP does not yet declare a license. WUWAOS's license does not apply to this repository.

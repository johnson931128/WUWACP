<p align="center">
  <img src="docs/assets/wuwacp-logo.svg" width="112" height="112" alt="WUWACP processor logo">
</p>

<h1 align="center">WUWACP</h1>

<p align="center">
  <strong>A from-scratch RV64 emulator built in C++20</strong><br>
  Step through RISC-V assembly or boot WUWAOS from disk with OpenSBI.
</p>

<p align="center">
  <a href="#quick-start">Quick start</a> ·
  <a href="https://johnson931128.github.io/WUWACP/">繁體中文架構與實作教科書</a> ·
  <a href="https://johnson931128.github.io/WUWACP/#animations">硬體互動圖解</a> ·
  <a href="docs/WORKBENCH.md">Workbench guide</a> ·
  <a href="docs/ARCHITECTURE.md">Architecture</a> ·
  <a href="docs/ROADMAP.md">Roadmap</a>
</p>

**WUWACP (WUWA Computing Platform)** models the architectural behavior of a RISC-V computer, not the timing of a specific processor. The same CPU core powers the desktop assembly workbench and the full-system emulator.

WUWACP 是從零實作的 RISC-V 64 位元模擬器。現在可以在桌面工作臺單步跑組語、看暫存器和記憶體；也可以透過 OpenSBI 與磁碟啟動 [WUWAOS](https://github.com/johnson931128/WUWAOS)。

第一次接觸電腦架構，可以從[螢幕上的 A 怎麼來](https://johnson931128.github.io/WUWACP/book/01-machine.html)開始。想先看 WUWAOS 怎麼啟動，請讀[三個開機檔案的分工](https://johnson931128.github.io/WUWACP/book/17-firmware.html)和[第一次開機實驗](https://johnson931128.github.io/WUWACP/book/19-lab.html)。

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

## Boot WUWAOS from disk

The firmware path takes three external files. Use the generic RV64 OpenSBI
`fw_dynamic.bin`, a 32 MiB WUWAOS flash image and a **writable copy** of a
WUFS disk containing `/boot/kernel.elf`. The firmware and flash files are
read-only. Guest disk writes persist. On Linux with the verified Ubuntu layout:

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --target wuwacp
./build/release/wuwacp --firmware --console /usr/share/qemu/opensbi-riscv64-generic-fw_dynamic.bin --flash ../WUWAOS/build/boot-flash.img --disk build/p7/boot.img
```

Use Ctrl+] to leave the console. See the [firmware boot guide](docs/FIRMWARE.md)
for creating a new disk, running on Windows and reproducing the QEMU comparison.
The normal boot command does not launch QEMU.

## Direct kernel development

`./build/wuwacp --direct /path/to/kernel.elf --max-steps 13000000` uses the
128 MiB single-hart supervisor platform with a generated FDT and a development
SBI layer. This mode bypasses firmware. Budgets include trap attempts.

### Direct-mode shell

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
| Bare-metal CLI | Static RV64 ELF loading and UART Hello World verified. Direct WUWAOS shell verified separately. |
| Firmware CLI | Reset ROM, OpenSBI v1.3, flash loader and WUFS kernel boot to an interactive shell on one hart. |

## Architecture

```text
Available:  RV64 source → GNU RISC-V binutils → workbench → Machine
                                                           └─ Hart → Bus → RAM / UART

Available:  guest ELF → wuwacp CLI → ELF loader → Machine → Hart → Bus → RAM / UART
```

Direct boot includes M/S/U state, trap routing, Sv39, virtual time, UART,
PLIC and one VirtIO block device. Firmware mode adds reset ROM, PMP, CLINT and read-only boot flash.
See the [architecture contract](docs/ARCHITECTURE.md) and [roadmap](docs/ROADMAP.md).

## Manual hardware checks

The default build excludes test executables. Choose one target, then run it
with an optional positive repeat count. For example, to exercise the CPU:

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --target bench_cpu
./build/release/tests/bench_cpu 3
```

The report includes PASS/FAIL, elapsed nanoseconds and guest instructions
retired. Direct device checks execute zero guest instructions. See the
[hardware check guide](tests/README.md) for individual targets and a full
WUWAOS time-slice exercise. No regression suite runs automatically.

## References

[WUWAOS](https://github.com/johnson931128/WUWAOS) · [RISC-V specifications](https://docs.riscv.org/) · [QEMU virt](https://www.qemu.org/docs/master/system/riscv/virt.html) · [RISC-V SBI](https://github.com/riscv-non-isa/riscv-sbi-doc) · [Repository notes](docs/REPOSITORY_METADATA.md)

## License

WUWACP does not yet declare a license. WUWAOS's license does not apply to this repository.

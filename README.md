# WUWACP

![Language](https://img.shields.io/badge/language-C%2B%2B20-00599C?logo=cplusplus&logoColor=white)
![Architecture](https://img.shields.io/badge/guest-RISC--V%20RV64-283272)
![Scope](https://img.shields.io/badge/scope-full--system%20emulator-555)
![Status](https://img.shields.io/badge/status-phase%201%20cpu%20interpreter-blue)

**WUWACP (WUWA Computing Platform)** is a from-scratch, C++20 RISC-V full-system emulator project. Its first long-term compatibility target is [WUWAOS](https://github.com/johnson931128/WUWAOS), an educational RV64 operating system currently run on QEMU's `virt` machine.

> **Status (2026-12-07): Phase 1 CPU interpreter implemented and unit-tested.**
> - **Implemented & Verified (local CTest):** C++20/CMake/Ninja/CTest build, `MemoryInterface`, `Hart` two-stage fetch/step loop, `rv64imac_zicsr_zifencei` + system instruction decoder, RV64IMAC + Zicsr + Zifencei single-hart executor, and baseline `CsrFile`.
> - **Not yet run / Planned:** external QEMU `virt` / `riscv-tests` differential verification, physical bus/RAM/UART/ELF loader (Phase 2), privileged M/S/U trap handling (Phase 3), Sv39 MMU (Phase 4), timer/PLIC/VirtIO (Phases 5–7).

中文簡介：WUWACP 計畫以 C++20 從零實作 RISC-V 64-bit 全系統模擬器，逐步支援 CPU、特權模式、Sv39 MMU、記憶體映射裝置與 VirtIO，最終在不修改 WUWAOS 核心的情況下啟動系統。初期以正確性、可觀測性與可測試性為優先，而非執行速度。

## Goals

- Emulate the **architectural behavior** of an RV64 computer, not gate-level hardware or cycle-accurate microarchitecture.
- Begin with an instruction-by-instruction interpreter; treat JIT and performance optimizations as later work.
- Support the WUWAOS toolchain's `rv64imac_zicsr_zifencei` target, required privileged ISA behavior, and Sv39 virtual memory.
- Reproduce the **relevant** QEMU `virt` platform contracts: guest physical address map, UART, timers, interrupt controller, device tree, and VirtIO MMIO.
- First boot a self-contained bare-metal program, then reach a WUWAOS UART shell, then support its existing OpenSBI/flash/disk boot sequence.
- Make correctness observable through architectural trace logs, isolated tests, and comparison against QEMU.

## Non-goals for the first release

Linux compatibility; multi-hart SMP; cycle-accurate pipelines and caches; dynamic binary translation; GPU, keyboard, tablet, or graphical desktop; universal compatibility with every `virt` device. These may be considered later, once the single-hart CLI path works.

## Planned architecture

```text
              Guest: WUWAOS / bare-metal RV64 ELF
                               |
                               v
+--------------------------------------------------------------+
|                     WUWACP (host C++20)                      |
|                                                              |
|  +---------------------+    +----------------------------+   |
|  | RV64 Hart           |    | Physical Bus               |   |
|  | GPR / PC            |<-->| RAM / ROM                  |   |
|  | Decode / Execute    |    | MMIO mapping               |   |
|  | CSR / Trap          |    | DMA access                 |   |
|  | Sv39 MMU            |    +----------------------------+   |
|  +---------------------+                  |                  |
|                                           v                  |
|                             +----------------------------+   |
|                             | MMIO Devices               |   |
|                             | UART / Timer / PLIC        |   |
|                             | VirtIO MMIO + Block Disk   |   |
|                             +----------------------------+   |
+--------------------------------------------------------------+
                               |
                               v
             Host: Linux (first) / Windows (later)
```

The CPU must access devices through the physical bus rather than calling guest-specific OS functions. VirtIO must model guest-visible queues and DMA; it must not bypass the guest driver with host-side syscall forwarding. Guest faults and interrupts change guest architectural state; they must not crash the host.

See [Architecture](docs/ARCHITECTURE.md) for module boundaries, boot contracts, and compatibility assumptions.

## Development roadmap

| Phase | Target | Acceptance gate |
| --- | --- | --- |
| 0 | Project foundation | Documents, build/test design, QEMU baseline recorded |
| 1 | RV64IMAC interpreter | Small instruction tests pass against a reference |
| 2 | RAM, MMIO bus, ELF loader, UART | Bare-metal ELF prints over serial |
| 3 | M/S/U privilege, CSRs, traps, minimal SBI | Controlled privilege transitions and trap tests pass |
| 4 | Sv39 translation and page faults | Page-table and user/kernel isolation tests pass |
| 5 | Timer and interrupts | Guest timer traps drive scheduling |
| 6 | PLIC and VirtIO block | WUWAOS reaches an interactive UART shell |
| 7 | Reset ROM, real OpenSBI and flash boot | Existing WUWAOS disk-boot path runs |
| 8 | TLB, debugger, optional devices and optimization | Independent verification for each additional feature |

See [Roadmap](docs/ROADMAP.md) for detailed prerequisites and test criteria. Phases are targets, not implementation claims.

## WUWAOS compatibility target

The current WUWAOS project builds RV64 code with `-march=rv64imac_zicsr_zifencei`, uses QEMU `-machine virt -m 128M`, and boots its kernel at `0x80200000`. Its CLI path uses an 16550-compatible UART, Sv39, SBI time services, PLIC and VirtIO block storage. It also has optional VirtIO graphics/input, which are explicitly deferred.

Two distinct boot modes are planned:

1. **Direct kernel boot (development shortcut):** load the WUWAOS ELF, set up a compatible S-mode entry environment and minimal SBI behavior, then execute the kernel. This is *not* full firmware emulation.
2. **Firmware/disk boot (full-system target):** start in M-mode, execute real OpenSBI, hand off to the flash bootloader, read `/boot/kernel.elf` through VirtIO, and enter WUWAOS.

The concrete device map and device-tree layout will be validated against the QEMU version used for the baseline; an approximate map is not considered proof of compatibility.

## Building and running

Verified on Windows with `g++ (MinGW-W64) 14.2.0`, CMake, Ninja, and CTest:

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

Current CTest suites (`4/4 PASS` on 2026-12-07):
- `cpu_state` — Hart GPR/PC reset, `x0` invariant, bounds checks
- `decoder` — 32-bit RV64IMA/Zicsr/Zifencei/System and 16-bit RV64C decoding and illegal encodings
- `cpu_execute` — RV64I, RV64M, RV64A (single-hart LR/SC and AMO), RV64C mixed-width execution, two-stage fetch boundaries, and traps
- `csr` — `CsrFile` and Zicsr read/write/read-only semantics and counter retirement

Linux builds and external QEMU / `riscv-tests` differential suites are `NOT_RUN`. There is no bootable machine CLI or ELF loader yet (planned for Phase 2).

## RV64 Assembly Workbench

The optional local desktop workbench uses the same CPU core to run assembly
programs in flat RAM. Edit source, assemble with GNU RISC-V binutils, then
step or run while inspecting PC, registers and memory. This is separate
from the full-system boot path. See the [workbench setup guide](docs/WORKBENCH.md).

## Verification approach

- Instruction/CSR/MMU unit tests must include boundary values and failure paths.
- Integration tests must report observable guest state, not merely “no crash.”
- QEMU provides a behavioral reference, not an excuse to copy its source code.
- Logs must distinguish **PASS**, **FAIL**, and **NOT_RUN**. Do not describe planned, simulated, or previously observed results as current test evidence.
- Commit small, reviewable changes with clear test results.

## Project documents

- [AGENTS.md](AGENTS.md) — repository-specific rules for Codex and other coding agents.
- [Architecture](docs/ARCHITECTURE.md) — planned hardware/software contracts.
- [Roadmap](docs/ROADMAP.md) — phase gates and acceptance criteria.
- [Repository metadata](docs/REPOSITORY_METADATA.md) — suggested GitHub description/topics.
- [WUWAOS](https://github.com/johnson931128/WUWAOS) — initial guest OS.
- [RISC-V specifications](https://docs.riscv.org/) · [QEMU `virt` documentation](https://www.qemu.org/docs/master/system/riscv/virt.html) · [RISC-V SBI specification](https://github.com/riscv-non-isa/riscv-sbi-doc)

## License

A license has not yet been selected for WUWACP. This repository is not implicitly licensed under WUWAOS's license.

# WUWACP — Implementation Roadmap

> **Current:** Phase 3–6 direct-boot gates and the Phase 7 firmware gate passed on a single hart. See the
> phase evidence below. The dated entries and matrix are historical snapshots.

> **Status as of 2026-12-07:** Phase 0 build/test harness and Phase 1 (`rv64imac_zicsr_zifencei` single-hart interpreter) are **implemented and verified by local CTest unit suites** (`4/4 PASS` on Windows MinGW-W64 `g++ 14.2.0` + CMake/Ninja/CTest). External QEMU `virt` / `riscv-tests` differential verification and Phases 2–8 remain **PLANNED / NOT_RUN**. Each phase is gated by observed tests, not dates or optimistic progress.

> **Workbench update (2026-12-09):** Its flat RAM and minimal UART TX/RX polling paths have passed Linux runner and GUI tests. This is not full-system Phase 2 acceptance; ELF boot and QEMU differential verification remain pending.

> **Physical bus update (2026-12-17):** The workbench now routes RAM and UART through a shared physical address table. Full-system Phase 2 still requires the machine CLI and the ELF UART boot test.

> **Machine update:** The core now owns single-hart flat-image execution, RAM, UART and reset through `Machine`. The workbench uses this API. Windows MinGW-W64 GCC 14.2 and WSL Ubuntu GCC 13.3 each built with CMake/Ninja and ran `ctest --test-dir <build> --output-on-failure --timeout 45`. Seven suites passed, including Machine and runner. Toolchain and GUI were skipped for missing GNU RISC-V binutils. ELF boot remains NOT_RUN.

> **Phase 2 bare-metal gate PASS:** Windows MinGW-W64 GCC 14.2 and WSL Ubuntu GCC 13.3 each passed 8 suites, 0 failed, 2 skipped (GNU RISC-V binutils unavailable for workbench toolchain and GUI). The current manual command is `./build/wuwacp tests/fixtures/hello.elf`. The Clang/LLD 18.1.3 guest entered at `0x80000002`, emitted `Hello World!` plus LF and reached a breakpoint at `0x8000002e` after 74 retired instructions. Full UART compatibility, QEMU differential and WUWAOS boot remain unverified.

## Definition of done for every phase

- The requested behavior exists in source and has a reproducible test.
- Build/test commands, environment, PASS/FAIL/NOT_RUN, and relevant output are recorded.
- New functionality does not break earlier accepted behavior.
- README and Architecture distinguish **implemented**, **verified**, and **planned**.
- One phase must not silently grow into the next.

## Phase 0 — Foundation and QEMU baseline

- Define the platform contract, initial ISA extensions, guest memory map, virtual-time model and direct-boot API.
- Establish a C++20/CMake/Ninja/CTest project (not yet present) and a documented Linux development command.
- Save an external or explicitly versioned baseline of WUWAOS running on QEMU `virt`, with QEMU version, exact command, ELF, DTB and UART output.
- Decide test fixture organization and a consistent CPU architectural trace format.

**Gate:** project builds and at least one real unit test executes; the QEMU baseline is reproducible.

## Phase 1 — CPU Interpreter

- CPU state: x0–x31, PC, RV64; little-endian instruction fetch.
- RV64I: integer, shifts, control flow, loads/stores, RV64 W variants.
- M extension; A extension including LR/SC and AMO (single-Hart first).
- C extension and proper 16/32-bit PC stepping; Zicsr / Zifencei.
- Illegal instructions and arithmetic corner cases; no silently skipped opcode.

**Gate:** focused ISA suites and known register/memory traces match the reference.

## Phase 2 — Physical Bus / RAM / UART / ELF

- Bounds-checked Guest RAM, address regions, MMIO dispatch, guest access widths.
- ELF64 PT_LOAD loader with segment validation, BSS zero-fill and entry point.
- 16550 UART's required register behavior with terminal output/input.
- Minimal machine CLI and small hand-authored / cross-compiled bare-metal fixture.

**Gate:** a standalone RV64 ELF prints `Hello World` from Guest instructions, not a host-side shortcut.

## Phase 3 — Privileged ISA and direct-boot contract

- M/S/U state; important status/interrupt/delegation CSRs.
- ecall, ebreak, trap entry, mret/sret, wfi, invalid CSR access.
- FDT construction and a0/a1 handoff for the selected direct-boot mode.
- Minimal SBI BASE/TIME implementation for S-mode, clearly isolated from later real firmware mode.

**Gate:** synthetic trap tests pass; WUWAOS reaches and executes its early entry path with observable state.

## Phase 4 — Sv39 MMU

- `satp`, three-level walk, 4KiB and superpage leaf semantics.
- User/supervisor permission, SUM/MXR, A/D, canonical addresses and page faults.
- `sfence.vma`; initially no TLB cache, so correctness is easier to verify.
- Regression tests for identity mappings, permissions and demand paging.

**Gate:** WUWAOS survives page-table activation and passes controlled fault/return tests.

## Phase 5 — Virtual clock / timer / interrupts

- Virtual time and timer registers required by the selected boot model.
- SBI TIME absolute deadlines in direct-boot mode; STIP behavior and trap delivery.
- Interrupt pending/enable, priority, delegation and wfi wake-up semantics.

**Gate:** Guest timer events can drive WUWAOS scheduling, with repeatable test evidence.

## Phase 6 — PLIC and VirtIO Block (first full CLI milestone)

- PLIC priority, enable, pending, claim and complete.
- Modern VirtIO MMIO feature negotiation, split virtqueue, Guest Physical DMA.
- Block read/write/FLUSH/reset and device IRQ completion; file-backed disk image.
- WUWAOS reads WUFS, reaches a serial shell and performs non-destructive file tests.

**Gate:** `wuwaos/>` is interactive; `echo`, `ls`, `ps`, basic processes and filesystem operations work. This is the primary v0.2 milestone.

## Phase 7 — Real firmware/disk boot (verified)

- Correct M-mode reset, ROM/flash mapping, PMP, low-level timer/interrupt behavior.
- Execute unmodified OpenSBI image (no fake firmware shortcut).
- Execute the WUWAOS flash bootloader and load `/boot/kernel.elf` from a VirtIO disk.
- Compare boot logs with QEMU `make run-disk` reference.

**Gate:** repeatable Reset ROM → OpenSBI → Flash Loader → WUWAOS shell path.

## Phase 8 — Optional extensions

TLB + ASID invalidation; GDB remote protocol; snapshot/replay; VirtIO GPU/tablet/keyboard; multi-Hart/PLIC/SBI IPI; basic-block cache/JIT. Each needs a separate design and validation milestone. None is required to finish Phase 6.

## Verification matrix (actual recorded status as of 2026-12-07)

| Area | Reference | WUWACP result | Status |
| --- | --- | --- | --- |
| RV64IMAC + Zicsr/Zifencei local unit tests | RISC-V Unprivileged Spec | `cpu_state`, `decoder`, `cpu_execute`, `csr` (`4/4` CTest, 0 warnings under `-Wall -Wextra -Wpedantic -Wconversion`, MinGW-W64 `g++ 14.2.0`) | PASS (local unit tests) |
| RV64IMAC external ISA / QEMU differential | `riscv-tests`, QEMU | — | NOT_RUN |
| CSR/traps/privilege (M/S/U) | Privileged ISA, QEMU | — | NOT_RUN |
| Sv39/page faults | Privileged ISA, WUWAOS tests | — | NOT_RUN |
| Full-system UART/MMIO | QEMU `virt`, WUWAOS UART driver | — | NOT_RUN |
| Timer/PLIC | SBI + QEMU `virt` | — | NOT_RUN |
| VirtIO block | VirtIO spec + WUWAOS driver | — | NOT_RUN |
| Direct kernel boot | WUWAOS `make run` | — | NOT_RUN |
| Firmware/disk boot | WUWAOS `make run-disk` | — | NOT_RUN |

## Phase 3 direct entry evidence

Windows GCC 14.2 Release, `build/release/tests/bench_privilege` and the README direct
command with the local WUWAOS build/kernel.elf. Boot banner, trap installation
and page pool reported. Expected next stop: satp write at 0x8020406a before Phase 4.
SBI TIME records a deadline. Timer delivery belongs to Phase 5.

## Phase 4 translation evidence

Windows Release: `build/release/tests/bench_mmu` covers superpages, access controls,
A/D and a fault, remap and SRET retry. The Phase 3 command with 17000000
attempts reached Sv39 and the user shell in polling mode without a disk.

## Phase 5 timer evidence

Windows Release: `bench_timer` drove SBI TIME, WFI and a delegated STIP trap.
Twice running direct mode with 25000000 slots and `--rx` containing
`demo sync` plus LF completed the child and wait, with 107 timer wakeups,
0 timer trap entries and 14482085 retired instructions each time. The guest
scheduler masks global interrupts in its idle loop. These runs show timed
wakeup, not CPU-bound preemption. WUWAOS kernel.elf SHA-256
`0a99372c004932a5b27320b57d17fdf035671647933d8bb741b48c775124c1a1`.

## Phase 6 direct shell evidence

Windows MinGW GCC 14.2 and WSL Ubuntu GCC 13.3 Release, WUWAOS checkout
`64b6640`, kernel hash above. Created a disposable WUFS3 disk using
`python ../WUWAOS/tools/make_disk.py --image build/direct/scratch.img --kernel ../WUWAOS/build/kernel-disk.elf --wufs3`.
The first Windows run used `--rx` to execute echo, ls, touch probe, write probe
hello, cat probe, spawn quick and ps. A scripted wait for PID 2 was wrong
because quick received PID 4. On both platforms the README console command
with piped input sent commands after each prompt. ls and cat found the saved
probe, echo worked, spawn quick followed by wait collected PID 4 with status
40, and ps showed UART and WUFS IRQ handlers, 44/44 block completions,
0 I/O or protocol errors. Ctrl+] ended each session. No physical terminal,
power-cut durability, swap device or firmware boot was tested.

## Manual hardware exercise follow-up

Phase 5 preemption PASS. A separate WUFS ELF ran a 1,500,000-iteration
loop in U-mode. Windows Release reported six STIP entries, six guest
time-slice expirations and six scheduler timer interrupts. The shell
collected exit status 37. The first script redundantly waited after run
had already collected the child. The [standalone exercise](../tests/README.md)
uses run followed by ps. WSL Ubuntu GCC 13.3 Release reported PASS with
112413892 retired instructions and six STIP entries. Timing is functional simulation, not cycle accuracy.

## Phase 7 evidence

[Disk boot and QEMU comparison](FIRMWARE.md) records the exact firmware,
flash and disk inputs, successful boot and preemption, negative boot check,
and selectable ROM, PMP and CLINT exercises. Phase 8 remains optional.
External ISA differential testing remains outstanding.

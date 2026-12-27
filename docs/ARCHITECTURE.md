# WUWACP — Architecture Contract

> **Status.** The workbench, direct boot and single-hart firmware boot are implemented.
> See [firmware checks](FIRMWARE.md) for tested configurations and limits.
> [初學者從這裡開始讀](https://johnson931128.github.io/WUWACP/book/01-machine.html)

## 1. Scope and guest platform

- Host: C++20; Linux first, Windows portability later.
- Guest: 64-bit little-endian RISC-V; initial extension target `rv64imac_zicsr_zifencei`.
- Execution: single Hart, interpreter, architectural (functional) emulation. Not cycle-accurate.
- RAM target: 128 MiB from guest physical address `0x80000000`, matching the WUWAOS QEMU CLI setup.
- Initial OS target: [WUWAOS](https://github.com/johnson931128/WUWAOS). The device model should remain generic and spec-driven.

The actual WUWAOS build flags and boot commands must be checked when implementation begins. A fresh QEMU `virt` baseline should record machine/firmware versions, Device Tree, memory map, and serial output before claiming byte-for-byte compatibility.

## 2. Module boundaries

Each memory or peripheral model has a dedicated implementation under
`src/memory/` (RAM, physical bus, MMU) or `src/devices/` (UART, timer, PLIC,
VirtIO block). The CPU uses separate hart, CSR, decoder, executor and trap
files under `src/cpu/`. Machine owns the models and connects their interfaces.
Host input and argument handling stay in the CLI. Manual measurement code
lives under `tests/` and is excluded from the default build.


| Module | Owns | Must not do |
| --- | --- | --- |
| Hart | GPRs, PC, current privilege, instruction step | Know WUWAOS-specific functions or filesystem format |
| Decoder / Execute | RV64 instruction decoding and architectural changes | Read host resources directly |
| CSR / Trap | CSR access checks, exception and interrupt state transitions | Auto-save all GPRs as if hardware did it |
| MMU | Sv39 walk, page checks, access context, optional future TLB | Silently map failed translations to RAM |
| Bus | Guest physical address routing, full-width region checks | Split a request or pretend MMIO is ordinary RAM |
| RAM | Bounds-checked little-endian guest memory | Own virtual address translation |
| Device | MMIO registers, device-specific event/state | Bypass guest-visible protocols |
| Machine | Hart wiring, devices, reset, virtual clock, scheduling | Implement guest OS syscalls |
| Loader / Firmware | ELF/PT_LOAD and the selected boot contract | Conflate direct boot with actual firmware execution |
| Diagnostics | Optional instruction/CSR/bus/trap trace | Change guest observable behavior when enabled |

## 3. Instruction and memory path

```text
Hart.step()
  -> pending interrupts? (architectural priority / masks)
  -> fetch instruction (MMU execute translation + physical bus)
  -> decode 16-bit compressed or 32-bit instruction
  -> perform architectural operation
       -> load/store: MMU translate -> bus -> RAM/MMIO
       -> CSR: checked CSR access
       -> fault/interrupt: trap entry with original fault PC
  -> commit PC / register state or take trap
```

Requirements: x0 is hard-wired to zero; RV64 word operations sign-extend as specified; misalignment and access fault behavior must be explicit; instruction fetch must honor instruction boundaries/permissions; illegal instruction remains a Guest Trap. An initial MMU may perform a page-table walk on every access; in that case, `sfence.vma` still exists but no TLB cache needs invalidation.

### Implemented: single-hart Machine and physical bus

`Machine` owns the hart, physical bus, RAM and polled UART. Construction takes a flat
image of up to 1 MiB and an optional host TX callback. Reset restores the original
image at RAM base, zeroes the remaining RAM, resets the hart and UART RX queue,
sets PC to the configured entry (RAM base by default) and SP to the exclusive RAM end, and clears the last step.
The workbench retains its own image limit (64 KiB reserved for stack), serial
log and command protocol. It clears the log separately on reset.

`step()` executes at most one instruction. `run(n)` returns the number retired
in that call. In bare mode a trap preserves the faulting PC and stops subsequent
execution until reset. System modes use the trap and clock paths described below.

`PhysicalBus` implements the hart's memory interface. Machine registers 1 MiB of RAM at
`0x80000000` and the 256-byte UART window at `0x10000000`. The bus rejects empty, overlapping,
and wrapping registrations. Each request must fit entirely inside one mapped region; otherwise it
returns `AccessFault` before calling a device. A request keeps its original width and receives an
endpoint-local offset. RAM checks alignment, and the UART adapter permits byte data transfers
only. The debugger's RAM view reads the RAM endpoint directly so it never consumes UART input.

### Implemented: bare-metal ELF entry

The CLI reads at most 16 MiB. The loader accepts little-endian RISC-V ELF64
`ET_EXEC` files using the standard ELF64 program header size and count encoding.
It checks table and file bounds before reading bytes. Nonempty `PT_LOAD` segments
must have equal virtual and physical addresses in RAM, ascending and disjoint
ranges, valid alignment and `p_filesz <= p_memsz`. A fresh zeroed image preserves
the BSS tail. The two-byte-aligned entry must have at least two file-backed bytes
in an executable segment. Reset restores that entry and image.

Dynamic loading, relocations and runtime segment protection are outside this
mode. The CPU checks instructions as it executes them. The CLI stops at any
trap and reports it on stderr. A breakpoint is the bare-metal stop convention.
The polled UART receives optional preloaded bytes and sends raw bytes to stdout.

## 4. Privilege and Sv39

Implemented in direct mode: enter S at the ELF entry, hart 0 in a0, FDT at
0x87e00000 in a1, 128 MiB RAM. The top 2 MiB are excluded from ELF placement.
M/S/U CSR checks, delegated trap entry and returns run in the CPU. The direct
SBI adapter handles S ECALL BASE/TIME. Bare and workbench modes stop on traps.


The machine must support M/S/U privileges, their relevant CSRs, exception/interrupt delegation, `mret`/`sret`, and `wfi`. Sv39 translation needs canonical address checks, three-level traversal, leaf/superpage rules, permissions (including SUM/MXR), and A/D handling. Validate `scause`/`stval`/`sepc` and S-mode return semantics independently.

Any minimal SBI implementation provided by the **direct-boot shortcut** is a development compatibility layer and must be kept out of the real OpenSBI execution path.

Implemented Sv39 with an uncached three-level walk on Machine fetch and data
accesses, 4 KiB / 2 MiB / 1 GiB pages, MPRV, SUM, MXR, hardware A/D updates and
privilege-checked SFENCE.VMA. Page-table accesses use physical bus operations.

## 5. Address map and devices

The target is the portion of QEMU `virt` needed by WUWAOS, not an invented board. Starting points for planning:

| Guest physical address | Intended model |
| --- | --- |
| `0x00001000` | 4 KiB reset ROM in firmware mode |
| `0x02000000` | CLINT/timer-related platform devices |
| `0x0C000000` | PLIC |
| `0x10000000` | 16550-compatible UART |
| `0x10001000` | VirtIO MMIO slots (beginning of region) |
| `0x20000000` | 32 MiB read-only boot flash in firmware mode |
| `0x80000000` | RAM, target 128 MiB |
| `0x80200000` | WUWAOS kernel entry **inside RAM**, not a separate device |

**Do not treat this abbreviated table as a complete authoritative map.** For every region verify range, overlap, interrupt line, device-tree `reg`, clock and actual QEMU revision. The firmware/boot platform may require additional registers and reset behavior.

The UART must model registers including the WUWAOS-used line-status bits. VirtIO MMIO must support modern (v2) negotiation, queue addresses, descriptor/avail/used rings, Guest Physical DMA, block I/O and FLUSH semantics. The PLIC must support device IRQ routing and claim/complete needed by the guest.

### Implemented direct-mode peripherals

A single supervisor PLIC context at 0x0c000000 handles 31 sources. UART RX
interrupts use ID 10. The optional writable raw disk at 0x10001000 uses ID 1.
VirtIO MMIO v2 exposes one split queue (up to 128 direct descriptors),
VERSION_1 and FLUSH. Transfers use RAM-only physical DMA. Requests use a
16-byte header, sector data descriptors and a one-byte status descriptor.
Queue processing is synchronous on notification. FLUSH calls the host sync
primitive. Reset clears transport state and preserves the backing image.

## 6. Two separate boot modes

### Development: direct kernel boot

1. Load an ELF64 kernel's PT_LOAD segments into Guest RAM and zero the BSS portions.
2. Build a valid Device Tree and supply the boot ABI (`a0` hart ID, `a1` DTB pointer).
3. Set a compatible S-mode entry environment and PC (WUWAOS currently `0x80200000`).
4. Provide only the minimal SBI services needed for early development.
5. Execute WUWAOS `entry.S`; verify early UART and traps.

This path deliberately skips executing real M-mode firmware. It must be labeled **direct boot**, not fully validated OpenSBI emulation.

### Implemented: firmware and disk boot

1. Reset the Hart in M-mode and execute boot ROM.
2. Run **real OpenSBI** with correct M-mode devices, PMP and trap behavior.
3. Hand off to WUWAOS's S-mode flash bootloader.
4. Expose the WUFS disk over VirtIO MMIO; bootloader loads `/boot/kernel.elf`.
5. Enter WUWAOS and verify shell, timer, page faults and block I/O.

The raw generic firmware starts at 0x80000000. Six RV64 instructions set a0
to mhartid, a1 to the FDT address (0x87e00000), a2 to the ROM's
[fw_dynamic_info v2](https://github.com/riscv-software-src/opensbi/blob/v1.3/include/sbi/fw_dynamic.h)
and jump to firmware. The next stage is the supervisor flash entry at
0x20000000. Only direct mode can call the host SBI adapter. Firmware mode
routes supervisor ECALL through the guest trap machinery.

The firmware hart implements 16 four-byte-granularity PMP entries with
TOR, NA4, NAPOT, priority and lock semantics. PMP checks cover translated
accesses and implicit page-table reads and A/D writes. The block transport
is at slot 0. Seven additional empty MMIO slots return device ID zero so the
flash loader can enumerate the bus. The flash is an immutable memory window
without write/erase commands. See [verification details](FIRMWARE.md).

## 7. Virtual time and verification

Direct mode advances the 10 MHz time CSR by one tick per execution slot,
including a waiting hart. SBI TIME selects the absolute STIP deadline.
WFI resumes on a locally enabled pending interrupt even with global delivery
masked. Priority and delegation are evaluated before fetching instructions.
In firmware mode a 10 MHz CLINT provides MSIP, mtimecmp and mtime at offsets
0, 0x4000 and 0xbff8. MTIP follows the unsigned deadline comparison.
OpenSBI programs the comparator and handles M-mode timer traps. The direct
mode deadline handler is disabled. Both models advance on execution slots,
including WFI idle slots.


- Isolate virtual time from host wall clock. Specify how instruction execution and device events advance Guest time before building timers; allow reproducible test mode.
- Trace architectural commits and trap state (PC, raw instruction, privilege, changed GPR/CSR, exception), with explicit opt-in.
- Use QEMU trace/architectural results as a differential reference; compare meaningful state at chosen checkpoints, not undefined log formatting.
- Failed Guest access produces a well-defined Guest fault/interrupt or modeled device error. Never dereference untrusted Guest Physical DMA addresses as unchecked host pointers.

## 8. Explicit deferrals

No JIT, cycle-accurate cache/pipeline, SMP, PCIe, complete Linux board, VirtIO GPU, keyboard or tablet in the first shell milestone. Add each only with a specific acceptance test and an approved roadmap change.

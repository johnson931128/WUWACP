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
initializes sp to the top of RAM. No firmware, MMIO, syscalls, or ELF boot are
provided here. Existing Hart semantics and the base executable remain unchanged.

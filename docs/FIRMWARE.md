# Phase 7 firmware boot

## Inputs and setup

Build a Release executable using the [README](../README.md). In the sibling
WUWAOS checkout build `make build/boot-flash.img build/kernel-disk.elf`
with the WUWAOS toolchain. A raw generic RV64 OpenSBI FW_DYNAMIC image
(up to 2 MiB) is required. The tested file ships with the Ubuntu QEMU
installation. No firmware or WUWAOS images are redistributed here.

From the WUWACP root on Windows with WSL Ubuntu, use a **new** disk path.
Only the preparation step needs the kernel ELF. Skip disk creation if you
already have a disposable WUFS image.

```powershell
New-Item -ItemType Directory -Force build/p7
wsl -d Ubuntu -- cp /usr/share/qemu/opensbi-riscv64-generic-fw_dynamic.bin build/p7/fw.bin
python ../WUWAOS/tools/make_disk.py --image build/p7/boot.img --kernel ../WUWAOS/build/kernel-disk.elf
./build/release/wuwacp.exe --firmware --console build/p7/fw.bin --flash ../WUWAOS/build/boot-flash.img --disk build/p7/boot.img
```

On Linux use mkdir and cp directly, python3 and the executable without
the .exe suffix. The disk is writable. Do not share it with another running
emulator. Ctrl+] exits the console. Without `--console`, firmware mode defaults
to 200 million execution slots. Exit 3 indicates budget exhaustion. Diagnostics
go to stderr. UART output alone goes to stdout.

## Independent checks

Choose one command. The disk exercises use temporary copies. The missing
kernel exercise renames the directory entry on the copy and leaves the
original disk intact.

```sh
python tests/firmware.py build/release/wuwacp.exe build/p7/fw.bin ../WUWAOS/build/boot-flash.img build/p7/boot.img
python tests/firmware.py build/release/wuwacp.exe build/p7/fw.bin ../WUWAOS/build/boot-flash.img build/p7/boot.img --missing-kernel
```

For the optional CPU-bound scheduling workload on Linux with Clang/LLD:

```sh
python3 tests/timeslice.py build/release/wuwacp ../WUWAOS --firmware build/p7/fw.bin
```

## Observed results

WUWAOS checkout `64b6640`. Versions tested were Windows MinGW GCC 14.2,
WSL Ubuntu GCC 13.3, OpenSBI v1.3 and QEMU 8.2.2. Input SHA-256 values:

| Input | SHA-256 |
| --- | --- |
| FW_DYNAMIC | `171a91cceeb419d5cf238008c77641a13c4783d2540fec9294b1ba969bfa095d` |
| boot-flash.img | `09f228a5730d75fea33db212094c191d3c29b8a3e2f7e85ad500667d96ea1d4f` |
| kernel-disk.elf | `2b7193342c43d2793965545d0d33a7daaea8d36e2fccfd76d70dcd4ad4851fc3` |
| Fresh boot.img | `27b1e188abebc710530dfddf372148672591dbb81ada537542832a6cabca98c4` |

The QEMU reference used a separate copy of boot.img and the WUWAOS
run-disk arguments. A four-second host timeout stopped QEMU after the prompt.

```sh
cp build/p7/boot.img build/p7/qemu.img
timeout 4 qemu-system-riscv64 -machine virt -smp 1 -m 128M -nographic -bios default -drive if=pflash,unit=0,format=raw,readonly=on,file=../WUWAOS/build/boot-flash.img -global virtio-mmio.force-legacy=false -drive file=build/p7/qemu.img,if=none,format=raw,id=wuwaos,cache=writeback -device virtio-blk-device,drive=wuwaos
```

| Checkpoint | WUWACP | QEMU |
| --- | --- | --- |
| OpenSBI and next mode | v1.3, S | v1.3, S |
| Firmware, flash and FDT addresses | 0x80000000, 0x20000000, 0x87e00000 | same |
| PMP count and granularity | 16, 4 bytes | same |
| Flash output | WUWAOS firmware loader, boot: entering kernel | same |
| Kernel | Sv39, existing WUFS mounted, wuwaos/> | same |
| PLIC | context 0, 31 sources | context 1, 95 sources |
| Reported privileged version | 1.10 | 1.12 |

- **PASS** Windows bounded boot completed echo, ls and ps with 123782233
  retired instructions in 150 million slots. A separate piped console session
  waited for prompts between commands, wrote and read a test file, then ran
  spawn quick, wait and ps. 93 block requests completed with zero I/O and
  protocol errors. The test exited via Ctrl+].
- **PASS** On a copy missing the kernel name the loader printed
  `boot: /boot/kernel.elf missing` and never entered the kernel.
- **PASS** The separate WUFS3 scheduling image on Windows and Linux retired
  127284523 instructions, delivered six S timer interrupts and collected the
  workload with status 37. Windows also recorded 236 machine timer interrupts.
- **PASS** Standalone ROM, CLINT, PMP and UART exercises on both hosts.
- **NOT_RUN** Other firmware versions, flash erase/program commands, multi-hart
  firmware, physical terminal testing and instruction-by-instruction QEMU
  differential checks. The comparison above covers boot checkpoints only.

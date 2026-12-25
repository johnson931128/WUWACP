"""Run one firmware boot exercise against a private copy of a WUFS disk."""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile
from time import perf_counter_ns


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("emulator", type=Path)
    parser.add_argument("firmware", type=Path)
    parser.add_argument("flash", type=Path)
    parser.add_argument("disk", type=Path)
    parser.add_argument("--missing-kernel", action="store_true")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        disk = Path(temp) / "guest.img"
        data = args.disk.read_bytes()
        if args.missing_kernel:
            # The fresh make_disk.py fixture has just one such directory entry.
            if data.count(b"kernel.elf") != 1:
                parser.error("Use a fresh WUFS image with a unique kernel.elf name")
            data = data.replace(b"kernel.elf", b"absent.elf")
        disk.write_bytes(data)
        start = perf_counter_ns()
        result = subprocess.run([
            args.emulator.resolve(), "--firmware", args.firmware, "--flash", args.flash,
            "--disk", disk, "--max-steps", "10000000" if args.missing_kernel else "150000000",
            "--rx", "echo phase7\nls\nps\n",
        ], capture_output=True, timeout=180)
        elapsed = perf_counter_ns() - start
    output = result.stdout.replace(b"\r", b"")
    stages = [b"OpenSBI v", b"WUWAOS firmware loader"]
    if args.missing_kernel:
        stages.append(b"boot: /boot/kernel.elf missing")
        ok = b"boot: entering kernel" not in output and b"wuwaos/>" not in output
    else:
        stages.extend([b"boot: entering kernel", b"WUWAOS booting...",
                       b"[fs] Mounted existing WUFS volume", b"wuwaos/> echo phase7",
                       b"\nphase7\n", b"wuwaos/> ls", b"boot/", b"wuwaos/> ps",
                       b"io_errors=0 protocol_errors=0", b"wuwaos/>"])
        ok = output.rstrip().endswith(b"wuwaos/>")
    cursor = 0
    for stage in stages:
        position = output.find(stage, cursor)
        if position == -1:
            print("Missing stage", stage)
            ok = False
            break
        cursor = position + len(stage)
    stats = dict(re.findall(rb"(\w+)=(\d+)", result.stderr))
    retired = int(stats.get(b"retired", 0))
    ok = ok and result.returncode == 3 and retired > 0
    print("missing-kernel" if args.missing_kernel else "firmware", "PASS" if ok else "FAIL",
          f"elapsed_ns={elapsed}", f"guest_retired={retired}")
    if not ok:
        print(output[-1200:], result.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

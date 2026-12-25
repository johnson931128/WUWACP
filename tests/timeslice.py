"""Manual whole-machine timer exercise on a disposable WUFS image."""
import argparse
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from time import perf_counter_ns


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("emulator", type=Path)
    parser.add_argument("wuwaos", type=Path)
    parser.add_argument("--firmware", type=Path, help="use OpenSBI fw_dynamic and the WUWAOS flash loader")
    args = parser.parse_args()
    root = args.wuwaos.resolve()
    source = Path(__file__).parent / "fixtures" / "timeslice.S"
    with tempfile.TemporaryDirectory() as temp:
        app = Path(temp) / "timeslice.elf"
        disk = Path(temp) / "timeslice.img"
        subprocess.run([
            "clang", "--target=riscv64-unknown-elf", "-march=rv64imac", "-mabi=lp64",
            "-nostdlib", "-fuse-ld=lld", "-Wl,-s,--build-id=none", "-T",
            root / "user/linker.ld", source, "-o", app,
        ], check=True)
        subprocess.run([
            sys.executable, root / "tools/make_disk.py", "--image", disk, "--wufs3",
            "--kernel", root / "build/kernel-disk.elf", "--install", app, "/bin/timeslice",
        ], check=True)
        boot = (["--firmware", args.firmware, "--flash", root / "build/boot-flash.img"]
                if args.firmware else ["--direct", root / "build/kernel.elf"])
        start = perf_counter_ns()
        result = subprocess.run([
            args.emulator.resolve(), *boot,
            "--disk", disk, "--max-steps", "150000000", "--rx", "run /bin/timeslice\nps\n",
        ], capture_output=True, timeout=120)
        elapsed = perf_counter_ns() - start
    stats = dict(re.findall(rb"(\w+)=(\d+)", result.stderr))
    retired = int(stats.get(b"retired", 0))
    interrupts = int(stats.get(b"timer_irqs", 0))
    output = result.stdout
    ok = (result.returncode == 3 and retired > 0 and interrupts >= 5
          and output.count(b"time slice expired") >= 5
          and b"timer_interrupts=%d" % interrupts in output
          and re.search(rb"\[wait\] collected PID=\d+ status=37\b", output)
          and b"io_errors=0 protocol_errors=0" in output
          and output.rstrip().endswith(b"wuwaos/>"))
    if args.firmware:
        ok = (ok and b"OpenSBI v" in output and b"boot: entering kernel" in output
              and int(stats.get(b"machine_timer_irqs", 0)) >= interrupts)
    print("timeslice", "PASS" if ok else "FAIL", f"elapsed_ns={elapsed}",
          f"guest_retired={retired}", f"timer_irqs={interrupts}")
    if not ok:
        print(output[-1600:], result.stderr, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

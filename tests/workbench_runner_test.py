"""Exercise the compiled workbench through its public stdin/stdout protocol."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def run(words, commands):
    with tempfile.TemporaryDirectory() as tmp:
        image = Path(tmp) / "fixture.bin"
        image.write_bytes(struct.pack("<" + "I" * len(words), *words))
        result = subprocess.run(
            [sys.argv[1], str(image)], input=commands, text=True,
            capture_output=True, check=True, timeout=5,
        )
    return [json.loads(line) for line in result.stdout.splitlines()]


# addi a0, zero, 42; ebreak
start, step, trap, stopped, reset = run(
    [0x02A00513, 0x00100073], "step\nstep\nstep\nreset\nquit\n"
)
assert start["pc"] == "0x80000000" and start["registers"][2] == "0x80100000"
assert step["pc"] == "0x80000004" and step["registers"][10] == "0x2a"
assert step["registers"][0] == "0x0"
assert trap["last"]["trap"]["name"] == "breakpoint" and trap["pc"] == step["pc"]
assert stopped["retired"] == 0 and reset == start
# ld a0, 0(zero) is a load outside RAM.
_, invalid = run([0x00003503], "step\nquit\n")
assert invalid["last"]["trap"]["name"] == "load-access-fault"
# jal zero, 0 never completes; it must stop at the requested budget.
_, bad, limit = run([0x0000006F], "run 0\nrun 12\nquit\n")
assert "error" in bad
assert limit["status"] == "limit" and limit["retired"] == 12
_, memory, outside = run([0x02A00513], "memory 80000000\nmemory ffffffffffffffff\nquit\n")
assert memory["bytes"][:5] == ["0x13", "0x5", "0xa0", "0x2", "0x0"]
assert "error" in outside

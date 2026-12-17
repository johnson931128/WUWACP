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

# lui t0,0x10000; lbu t1,5(t0); addi t1,zero,65; sb t1,0(t0); ebreak
uart = [0x100002B7, 0x0052C303, 0x04100313, 0x00628023, 0x00100073]
_, ready, stopped, reset = run(uart, "run 2\nrun 10\nreset\nquit\n")
assert ready["status"] == "limit" and ready["registers"][6] == "0x60", ready
assert ready["uart_hex"] == ""
assert stopped["last"]["trap"]["name"] == "breakpoint"
assert stopped["uart_hex"] == "41" and not stopped["uart_truncated"]
assert reset["uart_hex"] == ""

# Word transfers, writes to LSR, and instruction fetches must not touch TX.
for op, cause in (
    (0x0062A023, "store-amo-access-fault"),  # sw t1,0(t0)
    (0x006282A3, "store-amo-access-fault"),  # sb t1,5(t0)
    (0x00028067, "instruction-access-fault"),  # jalr zero,0(t0)
):
    _, fault = run([uart[0], uart[2], op], "run 10\nquit\n")
    assert fault["last"]["trap"]["name"] == cause and fault["uart_hex"] == "", fault

# Repeated TX output is bounded and remains separate from JSON framing.
_, burst = run([uart[0], uart[2], uart[3], 0xFFDFF06F], "run 10000\nquit\n")
assert burst["uart_truncated"] and burst["uart_hex"] == "41" * 4096

# UART RX: two status reads leave B/C queued; each data read consumes one.
lsr = 0x0052C303  # lbu t1,5(t0)
data = 0x0002C303  # lbu t1,0(t0)
reader = [uart[0], lsr, lsr, data, lsr, data, lsr, data, uart[-1]]
rx_test = run(reader, "rx 4243\nrun 2\n" + "step\n" * 6 + "rx 44\nreset\nquit\n")
start, injected, first, second, b, remaining, c, empty, nothing, queued, restarted = rx_test
assert start["uart_rx_pending"] == 0
assert injected == {"uart_rx_pending": 2}, injected
assert [(s["registers"][6], s["uart_rx_pending"]) for s in
        (first, second, b, remaining, c, empty, nothing)] == [
    ("0x61", 2), ("0x61", 2), ("0x42", 1), ("0x61", 1),
    ("0x43", 0), ("0x60", 0), ("0x0", 0),
]
assert queued == {"uart_rx_pending": 1} and restarted["uart_rx_pending"] == 0

# lhu t1,0(t0) must fault without consuming the queued UART byte.
_, _, wrong_width = run([uart[0], 0x0002D303], "rx 42\nrun 2\nquit\n")
assert wrong_width["last"]["trap"]["name"] == "load-access-fault"
assert wrong_width["uart_rx_pending"] == 1
# RAM stores and loads still round-trip without touching UART.
# auipc t0,0; addi t1,zero,65; sb t1,32(t0); lbu a0,32(t0); ebreak
_, ram_roundtrip = run(
    [0x00000297, 0x04100313, 0x02628023, 0x0202C503, 0x00100073], "run 10\nquit\n",
)
assert ram_roundtrip["last"]["trap"]["name"] == "breakpoint"
assert ram_roundtrip["registers"][10] == "0x41" and ram_roundtrip["uart_hex"] == ""

# auipc t0,0; lhu a0,1(t0): an in-RAM misaligned access remains distinct.
_, misaligned = run([0x00000297, 0x0012D503], "run 2\nquit\n")
assert misaligned["last"]["trap"]["name"] == "load-address-misaligned"

# Reject malformed or overflowing injections atomically; make the ring wrap.
_, malformed, full, overflow, room, wrapped, last_old, d, e = run(
    [uart[0]] + [data] * 18,
    "rx 424z\nrx " + "42" * 15 + "43\nrx 44\nrun 3\n"
    "rx 4445\nrun 14\nstep\nstep\nquit\n",
)
assert "error" in malformed and "error" in overflow
assert full == wrapped == {"uart_rx_pending": 16}
assert room["uart_rx_pending"] == 14
assert [(s["registers"][6], s["uart_rx_pending"]) for s in (last_old, d, e)] == [
    ("0x43", 2), ("0x44", 1), ("0x45", 0),
]

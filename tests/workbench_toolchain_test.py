"""Exercise installed GNU binutils and execute the assembled image on Hart."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from workbench.toolchain import assemble, BuildError, find_prefix

try:
    prefix = find_prefix(os.environ.get("WUWACP_GNU_PREFIX"))
except BuildError as error:
    print(error)
    sys.exit(77 if "WUWACP_GNU_PREFIX" not in os.environ else 1)

source = """.text
.global _start
_start:
    lla t0, result
    ld a0, 0(t0)
    lla t1, scratch
    ld a1, 0(t1)
    bne a1, zero, failed
    sd a0, 0(t1)
    ld a1, 0(t1)
    ebreak
failed:
    .word 0xffffffff

.data
.balign 8
result: .dword 42
.bss
.balign 8
scratch: .zero 8
"""
with tempfile.TemporaryDirectory() as temporary:
    folder = Path(temporary)
    program = assemble(source, folder, prefix)
    assert program.source_lines.get(0x80000000) == 4, program.source_lines
    result = subprocess.run(
        [sys.argv[1], str(program.binary)], input="run 50\nreset\nrun 50\nquit\n",
        text=True, capture_output=True, check=True, timeout=5,
    )
    _, trap, reset, again = map(json.loads, result.stdout.splitlines())
    assert trap["status"] == "trap" and trap["last"]["trap"]["name"] == "breakpoint"
    assert trap["registers"][10:12] == ["0x2a", "0x2a"]  # initialized data, BSS, RAM store/load
    assert reset["registers"][10:12] == ["0x0", "0x0"]
    assert again == trap
    for invalid, expected in (
        (".text\n_start:\n  not_a_riscv_instruction\n", "program.s:3"),
        (".text\n  addi a0, zero, 1\n.global _start\n_start:\n  ebreak\n", "_start must be"),
        (".text\n.global _start\n_start:\n  ebreak\n.bss\n.zero 1048576\n", "exceeds workbench RAM"),
    ):
        try:
            assemble(invalid, folder, prefix)
        except BuildError as error:
            assert expected in str(error), str(error)
        else:
            raise AssertionError("invalid source accepted")

"""Translate trusted local RV64 assembly using GNU binutils, not a custom assembler."""
from dataclasses import dataclass
import os
from pathlib import Path
import re
import shutil
import subprocess


class BuildError(Exception):
    pass


@dataclass(frozen=True)
class Program:
    binary: Path
    source_lines: dict[int, int]


def find_prefix(requested: str | None = None) -> str:
    prefixes = (requested,) if requested else (
        "riscv64-unknown-elf-", "riscv64-linux-gnu-",
    )
    for prefix in prefixes:
        if all(shutil.which(prefix + tool) for tool in ("as", "ld", "objcopy", "objdump")):
            return prefix
    raise BuildError("GNU RISC-V binutils not found (as, ld, objcopy, objdump). "
                     "Add them to PATH or specify --tool-prefix.")


def assemble(source: str, directory: Path, prefix: str) -> Program:
    """Assemble, link at the runner's fixed entry, and obtain line information."""
    directory = directory.resolve()
    script = Path(__file__).resolve().with_name("workbench.ld")
    (directory / "program.s").write_text(source + "\n", encoding="utf-8")

    def invoke(tool, *args):
        # A fresh private working directory per build is supplied by the caller.
        executable = shutil.which(prefix + tool)
        if executable is None:
            raise BuildError(f"GNU RISC-V tool not found: {prefix + tool}")
        try:
            result = subprocess.run(
                [str(Path(executable).resolve()), *args], cwd=directory,
                capture_output=True, encoding="utf-8", errors="replace",
                env={**os.environ, "LC_ALL": "C"}, timeout=8,
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
            )
        except (OSError, subprocess.TimeoutExpired) as exc:
            raise BuildError(f"{tool}: {exc}") from exc
        if result.returncode:
            reason = (result.stderr or result.stdout).strip() or f"exit {result.returncode}"
            raise BuildError(f"{tool}: {reason}")
        return result.stdout

    invoke("as", "-march=rv64imac_zicsr_zifencei", "-mabi=lp64",
           "-mno-relax", "--gdwarf-4", "-o", "program.o", "program.s")
    invoke("ld", "-m", "elf64lriscv", "--no-relax", "-T", str(script),
           "-o", "program.elf", "program.o")
    invoke("objcopy", "-O", "binary", "program.elf", "program.bin")
    table = invoke("objdump", "--dwarf=decodedline", "program.elf")
    source_lines = {
        int(address, 16): int(line)
        for line, address in re.findall(
            r"^\s*program\.s\s+(\d+)\s+(0x[0-9a-f]+)\b", table, re.M | re.I
        )
    }
    return Program(directory / "program.bin", source_lines)

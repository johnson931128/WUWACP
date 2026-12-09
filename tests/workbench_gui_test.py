"""Drive the real Tk widgets, GNU tools, and compiled runner together."""
import os
from pathlib import Path
import sys
import time

try:
    import tkinter as tk
except ImportError:
    print("Tkinter is not installed.")
    sys.exit(77)

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from workbench.app import Workbench
from workbench.toolchain import BuildError, find_prefix

try:
    prefix = find_prefix(os.environ.get("WUWACP_GNU_PREFIX"))
except BuildError as error:
    print(error)
    sys.exit(77 if "WUWACP_GNU_PREFIX" not in os.environ else 1)
try:
    root = tk.Tk()
except tk.TclError as error:
    print(f"No desktop display: {error}")
    sys.exit(77)

app = Workbench(root, Path(sys.argv[1]).resolve(), prefix)


def wait_for_build():
    deadline = time.monotonic() + 12
    while app.pending is not None and time.monotonic() < deadline:
        root.update()
        time.sleep(0.01)
    assert app.pending is None


try:
    root.update()
    assert app.editor.winfo_width() > 200 and app.regs.winfo_width() > 200
    assert app.controls[0].instate(["disabled"])
    app.build_button.invoke()
    wait_for_build()
    assert app.pc.get().endswith("0x80000000"), app.errors.get("1.0", "end")
    assert tuple(map(str, app.editor.tag_ranges("next"))) == ("5.0", "5.21")
    app.controls[0].invoke()  # Step
    assert app.snapshot["registers"][10] == "0x2a"
    assert app.regs.item("10", "tags") == ("changed",)
    app.controls[1].invoke()  # Run to breakpoint
    assert app.snapshot["registers"][11] == "0x32"
    assert "breakpoint" in app.state.get()
    assert len(app.memory.get().split()) == 16
    app.controls[2].invoke()  # Reset
    assert app.snapshot["registers"][10] == "0x0"
    app.editor.insert("end", "\nunknown_instruction\n")
    root.update()
    assert app.controls[0].instate(["disabled"])
    app.build_button.invoke()
    wait_for_build()
    assert app.runner is None
    assert "unknown_instruction" in app.errors.get("1.0", "end")
    app.editor.delete("1.0", "end")
    example = Path(__file__).resolve().parents[1] / "workbench/examples/uart_hello.s"
    app.editor.insert("1.0", example.read_text())
    app.build_button.invoke()
    wait_for_build()
    app.controls[1].invoke()  # Run actual guest code, including the LSR polling loop.
    assert app.serial.get("1.0", "end-1c") == "A"
    assert app.snapshot["uart_hex"] == "41" and "breakpoint" in app.state.get()
    app.controls[2].invoke()
    assert app.serial.get("1.0", "end-1c") == ""
    app.editor.delete("1.0", "end")
    app.editor.insert("1.0", example.with_name("uart_echo.s").read_text())
    app.build_button.invoke()
    wait_for_build()
    app.controls[1].invoke()  # Empty RX should poll and pause at the instruction limit.
    assert app.snapshot["status"] == "limit" and app.snapshot["uart_rx_pending"] == 0
    app.rx_text.set("BC")
    app.rx_button.invoke()
    assert app.rx_status.get() == "Queue: 2/16 B"
    app.controls[1].invoke()
    assert app.serial.get("1.0", "end-1c") == "BC"
    assert app.rx_status.get() == "Queue: 0/16 B" and "breakpoint" in app.state.get()
finally:
    app.close()

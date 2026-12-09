"""Local desktop front end for the WUWACP single-hart runner."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import subprocess
import tempfile
import tkinter as tk
from tkinter import ttk

from .toolchain import assemble, BuildError, find_prefix


EXAMPLE = """# Step through the instructions and watch a0 and a1.
.text
.global _start
_start:
    addi a0, zero, 42
    addi a1, a0, 8
    ebreak
"""
ABI = "zero ra sp gp tp t0 t1 t2 s0 s1 a0 a1 a2 a3 a4 a5 a6 a7 s2 s3 s4 s5 s6 s7 s8 s9 s10 s11 t3 t4 t5 t6".split()
CREATE_NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)


class Runner:
    def __init__(self, executable, binary):
        self.process = subprocess.Popen(
            [str(executable), binary.name], cwd=binary.parent, stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding="utf-8",
            creationflags=CREATE_NO_WINDOW,
        )
        try:
            self.initial = self.receive()
        except Exception:
            self.close()
            raise

    def receive(self):
        line = self.process.stdout.readline()
        if not line:
            code = self.process.wait(timeout=2)
            raise RuntimeError(self.process.stderr.read().strip() or f"Runner exited ({code}).")
        return json.loads(line)

    def command(self, command):
        self.process.stdin.write(command + "\n")
        self.process.stdin.flush()
        return self.receive()

    def close(self):
        try:
            if self.process.poll() is None:
                self.process.terminate()
                try:
                    self.process.wait(timeout=1)
                except subprocess.TimeoutExpired:
                    self.process.kill()
                    self.process.wait(timeout=1)
        finally:
            for pipe in (self.process.stdin, self.process.stdout, self.process.stderr):
                pipe.close()


class Workbench:
    def __init__(self, root, runner_path, prefix):
        self.root = root
        self.runner_path = runner_path
        self.requested_prefix = prefix
        self.runner = None
        self.directory = None
        self.program = None
        self.loaded_source = None
        self.snapshot = None
        self.pending = None
        self.closing = False
        self.pool = ThreadPoolExecutor(max_workers=1)
        self.state = tk.StringVar(value="No program loaded")
        self.pc = tk.StringVar(value="PC  •  —")
        self.last = tk.StringVar(value="Last instruction: —")
        self.address = tk.StringVar(value="0x80000000")
        self.memory = tk.StringVar(value="—")
        self.serial_title = tk.StringVar(value="UART TX")
        self.rx_text = tk.StringVar()
        self.rx_status = tk.StringVar(value="Queue: 0/16 B")
        self.setup()
        self.root.protocol("WM_DELETE_WINDOW", self.close)

    def setup(self):
        root = self.root
        root.title("WUWACP | RV64 Assembly Workbench")
        root.geometry("1100x720")
        root.minsize(800, 570)

        styles = ttk.Style(root)
        styles.theme_use("clam")
        styles.configure("Title.TLabel", font=("TkDefaultFont", 17, "bold"))
        styles.configure("Pane.TLabel", font=("TkDefaultFont", 12, "bold"))
        styles.configure("Treeview", rowheight=24)

        frame = ttk.Frame(root, padding=14)
        frame.pack(fill="both", expand=True)
        ttk.Label(frame, text="WUWACP  /  RV64 Workbench", style="Title.TLabel").pack(anchor="w")
        ttk.Label(frame, text="SINGLE HART   •   FLAT RAM   •   LOCAL SESSION").pack(anchor="w", pady=(2, 10))
        bar = ttk.Frame(frame)
        bar.pack(fill="x", pady=(0, 10))
        self.build_button = ttk.Button(bar, text="Assemble", command=self.build)
        self.build_button.pack(side="left", padx=(0, 5))
        self.controls = []
        for label, command in (("Step", "step"), ("Run (100k max)", "run 100000"), ("Reset", "reset")):
            button = ttk.Button(bar, text=label, command=lambda cmd=command: self.execute(cmd))
            button.pack(side="left", padx=(0, 5))
            self.controls.append(button)

        panes = ttk.Panedwindow(frame, orient="horizontal")
        panes.pack(fill="both", expand=True)
        left = ttk.Frame(panes, padding=(0, 0, 9, 0))
        right = ttk.Frame(panes, padding=(9, 0, 0, 0))
        panes.add(left, weight=3)
        panes.add(right, weight=2)
        ttk.Label(left, text="01   Assembly", style="Pane.TLabel").pack(anchor="w", pady=(0, 6))
        editor_frame = ttk.Frame(left)
        editor_frame.pack(fill="both", expand=True)
        self.editor = tk.Text(editor_frame, wrap="none", width=44, height=16, undo=True,
                              font="TkFixedFont", background="#172433", foreground="#e5ecf4",
                              insertbackground="white", padx=10, pady=9, relief="flat")
        editor_scroll = ttk.Scrollbar(editor_frame, command=self.editor.yview)
        self.editor.configure(yscrollcommand=editor_scroll.set)
        editor_scroll.pack(side="right", fill="y")
        self.editor.pack(side="left", fill="both", expand=True)
        self.editor.tag_configure("next", background="#284e69", foreground="#ffffff")
        self.editor.insert("1.0", EXAMPLE)
        self.editor.edit_modified(False)
        self.editor.bind("<<Modified>>", self.on_edit)
        self.errors = tk.Text(left, height=4, wrap="word", state="disabled", font="TkFixedFont")
        self.errors.pack(fill="x", pady=(7, 0))

        ttk.Label(right, text="02   CPU State", style="Pane.TLabel").pack(anchor="w", pady=(0, 6))
        ttk.Label(right, textvariable=self.pc, font="TkFixedFont").pack(anchor="w")
        ttk.Label(right, textvariable=self.last, wraplength=330).pack(anchor="w", pady=(3, 6))
        regs_frame = ttk.Frame(right)
        regs_frame.pack(fill="both", expand=True)
        self.regs = ttk.Treeview(regs_frame, columns=("register", "value"), show="headings", height=10)
        self.regs.heading("register", text="Register")
        self.regs.heading("value", text="Value (hex)")
        self.regs.column("register", width=90, minwidth=70, stretch=False)
        self.regs.column("value", width=170, minwidth=120)
        regs_scroll = ttk.Scrollbar(regs_frame, command=self.regs.yview)
        self.regs.configure(yscrollcommand=regs_scroll.set)
        regs_scroll.pack(side="right", fill="y")
        self.regs.pack(side="left", fill="both", expand=True)
        self.regs.tag_configure("changed", foreground="#045b3d", background="#c9f3df")
        for i, name in enumerate(ABI):
            self.regs.insert("", "end", iid=str(i), values=(f"x{i}  {name}", "—"))
        mem = ttk.Frame(right)
        mem.pack(fill="x", pady=(8, 3))
        ttk.Label(mem, text="RAM  /  16 bytes").pack(side="left")
        entry = ttk.Entry(mem, textvariable=self.address, width=13)
        entry.pack(side="left", padx=6)
        entry.bind("<Return>", lambda _event: self.inspect_memory())
        view = ttk.Button(mem, text="Read", command=self.inspect_memory)
        view.pack(side="left")
        self.controls.append(view)
        ttk.Label(right, textvariable=self.memory, font="TkFixedFont", wraplength=280).pack(anchor="w")
        ttk.Label(right, textvariable=self.serial_title).pack(anchor="w", pady=(7, 2))
        self.serial = tk.Text(right, height=3, state="disabled", wrap="char", font="TkFixedFont",
                              background="#172433", foreground="#e5ecf4", padx=6, pady=4)
        self.serial.pack(fill="x")
        rx_row = ttk.Frame(right)
        rx_row.pack(fill="x", pady=(4, 0))
        ttk.Label(rx_row, text="UART RX").pack(side="left")
        self.rx_entry = ttk.Entry(rx_row, textvariable=self.rx_text, width=12)
        self.rx_entry.pack(side="left", fill="x", expand=True, padx=5)
        self.rx_entry.bind("<Return>", lambda _event: self.send_rx())
        self.rx_button = ttk.Button(rx_row, text="Send", command=self.send_rx)
        self.rx_button.pack(side="left")
        ttk.Label(right, textvariable=self.rx_status).pack(anchor="w")
        self.controls.extend((self.rx_entry, self.rx_button))
        ttk.Label(frame, textvariable=self.state).pack(anchor="w", pady=(9, 0))
        self.toggle_controls()

    def source(self):
        return self.editor.get("1.0", "end-1c")

    def toggle_controls(self):
        ready = self.runner is not None and self.loaded_source == self.source() and self.pending is None
        for button in self.controls:
            button.configure(state="normal" if ready else "disabled")
        self.build_button.configure(state="disabled" if self.pending is not None else "normal")

    def on_edit(self, _event):
        if self.editor.edit_modified():
            self.editor.edit_modified(False)
            self.editor.tag_remove("next", "1.0", "end")
            if self.runner is not None and self.pending is None:
                if self.loaded_source == self.source():
                    self.render(self.snapshot, refresh_memory=False)
                else:
                    self.state.set("Source changed. Assemble again to run it.")
            self.toggle_controls()

    def diagnostics(self, value):
        self.errors.configure(state="normal")
        self.errors.delete("1.0", "end")
        self.errors.insert("1.0", value)
        self.errors.configure(state="disabled")

    def show_serial(self, uart_hex="", truncated=False):
        text = bytes.fromhex(uart_hex).decode("utf-8", errors="replace")
        self.serial_title.set("UART TX  (last 4 KiB)" if truncated else "UART TX")
        current = self.serial.get("1.0", "end-1c")
        if text != current:
            self.serial.configure(state="normal")
            self.serial.delete("1.0", "end")
            self.serial.insert("1.0", text)
            self.serial.see("end")
            self.serial.configure(state="disabled")

    def release_session(self):
        if self.runner is not None:
            self.runner.close()
            self.runner = None
        if self.directory is not None:
            self.directory.cleanup()
            self.directory = None

    def build(self):
        if self.pending is not None:
            return
        self.release_session()
        self.program = self.loaded_source = self.snapshot = None
        self.pc.set("PC  •  —")
        self.last.set("Last instruction: —")
        self.memory.set("—")
        self.show_serial()
        self.rx_status.set("Queue: 0/16 B")
        self.editor.tag_remove("next", "1.0", "end")
        for i, name in enumerate(ABI):
            self.regs.item(str(i), values=(f"x{i}  {name}", "—"), tags=())
        source = self.source()
        self.state.set("Assembling…")
        self.diagnostics("")
        self.pending = self.pool.submit(self.prepare, source)
        self.toggle_controls()
        self.root.after(25, self.poll_build)

    def prepare(self, source):
        if not self.runner_path.is_file():
            raise BuildError(f"Runner not found: {self.runner_path}\nBuild wuwacp_workbench first.")
        prefix = find_prefix(self.requested_prefix)
        directory = tempfile.TemporaryDirectory(prefix="wuwacp-")
        try:
            program = assemble(source, Path(directory.name), prefix)
            return directory, program, Runner(self.runner_path, program.binary), source
        except Exception:
            directory.cleanup()
            raise

    def poll_build(self):
        if not self.pending.done():
            self.root.after(25, self.poll_build)
            return
        pending, self.pending = self.pending, None
        try:
            self.directory, self.program, self.runner, self.loaded_source = pending.result()
            if not self.closing:
                self.render(self.runner.initial)
                if self.source() != self.loaded_source:
                    self.state.set("Source changed during build. Assemble again to run it.")
        except (BuildError, OSError, RuntimeError, ValueError, subprocess.SubprocessError) as error:
            if not self.closing:
                self.diagnostics(str(error))
                self.state.set("Assembly / load failed")
        if self.closing:
            self.close()
        else:
            self.toggle_controls()

    def execute(self, command):
        if self.runner is None or self.loaded_source != self.source():
            return
        try:
            result = self.runner.command(command)
            if "error" in result:
                self.diagnostics(result["error"])
                return
            self.render(result)
        except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as error:
            self.runner_failed(error)

    def runner_failed(self, error):
        self.release_session()
        self.state.set("Runner stopped")
        self.diagnostics(str(error))
        self.toggle_controls()

    def send_rx(self):
        if self.runner is None or self.loaded_source != self.source():
            return
        data = self.rx_text.get().encode("utf-8")
        if not data:
            return
        if len(data) > 16:
            self.diagnostics("UART RX accepts at most 16 UTF-8 bytes per send.")
            return
        try:
            result = self.runner.command("rx " + data.hex())
            if "error" in result:
                self.diagnostics(result["error"])
                return
            self.diagnostics("")
            self.rx_text.set("")
            self.rx_status.set(f"Queue: {result['uart_rx_pending']}/16 B")
        except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as error:
            self.runner_failed(error)

    def inspect_memory(self):
        if self.runner is None or self.loaded_source != self.source():
            return
        try:
            view = self.runner.command("memory " + self.address.get().strip())
            text = view["error"] if "error" in view else " ".join(
                f"{int(byte, 16):02x}" for byte in view["bytes"]
            )
            self.memory.set(text)
        except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as error:
            self.runner_failed(error)

    def render(self, result, refresh_memory=True):
        previous = self.snapshot["registers"] if self.snapshot else result["registers"]
        self.snapshot = result
        self.show_serial(result["uart_hex"], result["uart_truncated"])
        self.rx_status.set(f"Queue: {result['uart_rx_pending']}/16 B")
        self.pc.set(f"PC  •  {result['pc']}")
        last = result["last"]
        if last is None:
            self.last.set("Last instruction: —")
        else:
            detail = last["trap"]["name"] if last["trap"] else f"{last['length']} bytes"
            self.last.set(f"Last: {last['pc']}  ·  {last['raw']}  ·  {detail}")
        first_change = None
        for i, (old, new) in enumerate(zip(previous, result["registers"])):
            changed = old != new
            if changed and first_change is None:
                first_change = str(i)
            self.regs.item(str(i), values=(f"x{i}  {ABI[i]}", f"0x{int(new, 16):016x}"),
                           tags=("changed",) if changed else ())
        if first_change is not None:
            self.regs.see(first_change)
        self.editor.tag_remove("next", "1.0", "end")
        if self.source() == self.loaded_source:
            line = self.program.source_lines.get(int(result["pc"], 16))
            if line:
                self.editor.tag_add("next", f"{line}.0", f"{line}.end")
                self.editor.see(f"{line}.0")
        messages = {
            "ready": "Ready  •  Step or Run",
            "stepped": "Stepped one instruction",
            "limit": f"Paused after {result['retired']:,} instructions. Run again to continue.",
            "trap": f"Stopped at guest trap: {last['trap']['name']}" if last and last["trap"] else "Stopped",
        }
        self.state.set(messages[result["status"]])
        if refresh_memory:
            self.inspect_memory()

    def close(self):
        if self.pending is not None:
            self.closing = True
            self.root.withdraw()
            return
        self.release_session()
        self.pool.shutdown(wait=False)
        self.root.destroy()


def main():
    project = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runner", type=Path, help="Path to the compiled wuwacp_workbench executable")
    parser.add_argument("--tool-prefix", help="GNU tool prefix, optionally including its full directory")
    args = parser.parse_args()
    default = project / "build" / ("wuwacp_workbench.exe" if os.name == "nt" else "wuwacp_workbench")
    root = tk.Tk()
    Workbench(root, (args.runner or default).resolve(), args.tool_prefix)
    root.mainloop()


if __name__ == "__main__":
    main()

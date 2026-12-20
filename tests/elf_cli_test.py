"""Exercise the real CLI with a linked guest and invalid ELF variants."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

CLI = sys.argv.pop(1)
HELLO = Path(__file__).parent / "fixtures" / "hello.elf"
BASE = 0x80000000
MAX64 = (1 << 64) - 1


class ElfCliTest(unittest.TestCase):
    def run_image(self, image, expected, *args):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "guest.elf"
            path.write_bytes(image)
            result = subprocess.run([CLI, path, *args], capture_output=True, timeout=5)
        self.assertEqual(result.returncode, expected, result.stderr)
        if expected != 0:
            self.assertEqual(result.stdout, b"")
        return result

    def test_uart(self):
        image = HELLO.read_bytes()
        result = self.run_image(image, 0)
        self.assertEqual(result.stdout, b"Hello World!\n")
        self.assertIn(b"trap=breakpoint", result.stderr)
        # Changing only guest data must change the output.
        altered = image.replace(b"Hello World!", b"Hello Guest!")
        self.assertEqual(self.run_image(altered, 0).stdout, b"Hello Guest!\n")
        self.run_image(image, 3, "--max-steps", "1")
        self.run_image(image, 2, "--max-steps", "0")
        self.run_image(image, 2, "--rx", "x" * 17)

    def test_guest_trap_and_echo(self):
        image = bytearray(HELLO.read_bytes())
        struct.pack_into("<Q", image, 24, BASE)
        self.assertIn(b"trap=", self.run_image(image, 1).stderr)
        code = struct.unpack_from("<Q", image, 64 + 8)[0]
        # lui t0,0x10000; lbu t1,0(t0); sb t1,0(t0); ebreak
        struct.pack_into("<4I", image, code, 0x100002b7, 0x0002c303, 0x00628023, 0x00100073)
        self.assertEqual(self.run_image(image, 0, "--rx", "Z").stdout, b"Z")

    def test_invalid_headers_and_segments(self):
        original = HELLO.read_bytes()
        for length in (0, 63, 64, 200, 513):
            with self.subTest(length=length):
                self.run_image(original[:length], 2)
        first, second = 64, 64 + 56
        for offset, fmt, value in [
            (0, "B", 0), (4, "B", 1), (5, "B", 2), (6, "B", 0),
            (16, "H", 3), (18, "H", 62), (20, "I", 0),
            (24, "Q", BASE + 1), (24, "Q", BASE + 0x1000), (24, "Q", MAX64),
            (32, "Q", MAX64), (52, "H", 1), (54, "H", 0), (56, "H", 0xffff),
            (first, "I", 2), (first, "I", 3), (first + 4, "I", 4),
            (first + 8, "Q", MAX64), (first + 8, "Q", 257),
            (first + 24, "Q", BASE + 2), (first + 32, "Q", 100),
            (first + 40, "Q", MAX64), (first + 48, "Q", 3),
            (second + 40, "Q", 1024 * 1024),
        ]:
            with self.subTest(offset=offset, value=value):
                image = bytearray(original)
                struct.pack_into("<" + fmt, image, offset, value)
                self.run_image(image, 2)
        for address in (BASE, 0x10000000, MAX64 - 255):
            image = bytearray(original)
            struct.pack_into("<QQ", image, second + 16, address, address)
            self.run_image(image, 2)


if __name__ == "__main__":
    unittest.main()

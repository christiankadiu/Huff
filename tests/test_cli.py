"""Run with python3 tests/test_cli.py path/to/huff."""
import os
import random
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

HUFF = Path(sys.argv.pop(1)).resolve()


class HuffCLI(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)

    def cli(self, *args, code=0):
        result = subprocess.run([HUFF, *args], cwd=self.root, capture_output=True,
                                timeout=30)
        self.assertEqual(result.returncode, code, result.stderr)
        return result

    def archive(self, data):
        (self.root / "input").write_bytes(data)
        self.cli("compress", "input", "archive")
        return self.root / "archive"

    def test_round_trips(self):
        rng = random.Random(123)
        for index, data in enumerate((b"", b"Z", b"Z" * 65537, bytes(range(256)),
                                      bytes(rng.randrange(256) for _ in range(70000)))):
            with self.subTest(size=len(data)):
                source, packed, restored = (name + str(index) for name in ("in", "arc", "out"))
                (self.root / source).write_bytes(data)
                self.cli("compress", source, packed)
                self.assertIn(("Original size:   %d bytes" % len(data)).encode(),
                              self.cli("info", packed).stdout)
                self.cli("decompress", packed, restored)
                self.assertEqual((self.root / restored).read_bytes(), data)

    def test_output_limit(self):
        self.archive(b"A" * 33)
        self.cli("decompress", "archive", "output", "--max-output-bytes", "32", code=9)
        self.assertFalse((self.root / "output").exists())
        for invalid in ["-1", "1byte", "", "18446744073709551616"]:
            self.cli("decompress", "archive", "output", "--max-output-bytes", invalid, code=2)
        self.cli("decompress", "archive", "output", "--max-output-bytes", "33")
        self.assertEqual((self.root / "output").read_bytes(), b"A" * 33)

    def test_empty_at_zero_limit(self):
        self.archive(b"")
        self.cli("decompress", "archive", "out", "--max-output-bytes", "0")
        self.assertEqual((self.root / "out").read_bytes(), b"")

    def test_invalid_archive_cleanup(self):
        path = self.archive(b"AAB")
        good = path.read_bytes()
        # Extend, truncate, change a padding bit, or change one decoded symbol.
        for data in [good + b"X", good[:-1], good[:-1] + bytes([good[-1] ^ 1]),
                     good[:-1] + bytes([good[-1] ^ 128])]:
            path.write_bytes(data)
            self.cli("decompress", "archive", "out", code=6)
            self.assertEqual(sorted(p.name for p in self.root.iterdir()), ["archive", "input"])

    def test_existing_output(self):
        self.archive(b"data")
        self.cli("compress", "input", "input", code=2)
        self.cli("decompress", "archive", "input", code=7)
        self.assertEqual((self.root / "input").read_bytes(), b"data")

    @unittest.skipIf(os.name == "nt", "symlinks on Windows may require extra privileges")
    def test_dangling_destination(self):
        self.archive(b"original")
        (self.root / "out").symlink_to("absent")
        self.cli("decompress", "archive", "out", code=7)
        self.assertTrue((self.root / "out").is_symlink())
        self.assertFalse((self.root / "absent").exists())

    def test_competing_writers(self):
        data = bytes(range(256)) * 2048
        self.archive(data)
        processes = [subprocess.Popen([HUFF, "decompress", "archive", "out"], cwd=self.root,
                                      stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                     for _ in range(4)]
        self.assertEqual(sorted(p.wait(timeout=30) for p in processes), [0, 7, 7, 7])
        self.assertEqual((self.root / "out").read_bytes(), data)
        self.assertEqual(sorted(p.name for p in self.root.iterdir()), ["archive", "input", "out"])

    def test_cli(self):
        self.assertIn(b"--max-output-bytes", self.cli("--help").stdout)
        self.assertTrue(self.cli("--version").stdout.startswith(b"huff "))
        self.cli("compress", code=2)
        self.cli("info", "missing", code=3)


if __name__ == "__main__":
    unittest.main()

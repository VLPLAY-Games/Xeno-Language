import os
from pathlib import Path
import subprocess
import tempfile
import unittest

BINARY = Path(__file__).resolve().parents[1] / "build/xeno"


class CLITests(unittest.TestCase):
    def test_version(self):
        self.assertEqual(self.command("--version").stdout.strip(), "1.0.1")

    def command(self, *args, source=""):
        return subprocess.run([str(BINARY), *args], input=source, text=True, capture_output=True, timeout=15)

    def test_check_run_disasm_and_error_codes(self):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "main.xeno"
            path.write_text('print = 18446744073709551615u64\n')
            self.assertEqual(self.command("check", str(path)).returncode, 0)
            result = self.command("run", str(path))
            self.assertEqual((result.returncode, result.stdout.strip()), (0, "18446744073709551615"))
            self.assertIn("PUSH_VALUE", self.command("disasm", str(path)).stdout)
            path.write_text("set bad ???\n")
            self.assertEqual(self.command("check", str(path)).returncode, 1)
            self.assertEqual(self.command("run", str(path) + ".missing").returncode, 2)

    def test_repl_preserves_functions_records_and_buffers(self):
        result = self.command("repl", source='''set counter 1
set counter counter + 1
func add(n:int):int
return n + counter
endfunc
add(10)
import records
import bytes
set r records.new()
set r.value "kept"
set b bytes.fromString("buffer")
r.value
bytes.toString(b)
.quit
''')
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("12\n", result.stdout)
        self.assertIn("kept\n", result.stdout)
        self.assertIn("buffer\n", result.stdout)

    def test_no_replay_and_open_handle_survives_commands(self):
        with tempfile.TemporaryDirectory() as root:
            result = self.command("--root", root, "--allow-write", "repl", source='''import files as f
import bytes as b
set h f.open("out", "a")
f.write(h, b.fromString("x"))
set another 1
f.close(h)
.quit
''')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual((Path(root) / "out").read_bytes(), b"x")

    def test_filesystem_root_and_readonly(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "root"
            root.mkdir()
            outside = Path(directory) / "outside"
            outside.write_text("private")
            result = self.command("--root", str(root), "repl", source='import files\nfiles.open("out", "w")\n.quit\n')
            self.assertEqual(result.returncode, 1)
            self.assertFalse((root / "out").exists())
            for name in ["../outside", "link"]:
                if name == "link":
                    os.symlink(outside, root / "link")
                result = self.command("--root", str(root), "--allow-write", "repl", source=f'import files\nfiles.open("{name}", "r")\n.quit\n')
                self.assertEqual(result.returncode, 1)

    def test_bad_line_does_not_destroy_session(self):
        result = self.command("repl", source="set x 7\nset bad ???\nx\n.quit\n")
        self.assertEqual(result.returncode, 1)
        self.assertIn("7\n", result.stdout)

    def test_eof_during_input_and_incomplete_block(self):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "input.xeno"
            path.write_text("input x\n")
            result = self.command("run", str(path))
            self.assertEqual(result.returncode, 1)
            self.assertIn("End of input", result.stderr)
        self.assertEqual(self.command("repl", source="func unfinished()\n").returncode, 1)


if __name__ == "__main__":
    unittest.main()

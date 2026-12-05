#!/usr/bin/env python3
"""Check that unfinished driver phases require explicit progress markers."""
import contextlib
import importlib.util
import io
from pathlib import Path
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("stats", ROOT / "contrib/benchexec/stats.py")
stats = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(stats)


class Phases(unittest.TestCase):
    def test_progress_and_truncation(self):
        walk = "[INFO] Walk time: 1.250s (2 checks, 3 symbols)\n"
        cases = {
            "frontend": ("[PROGRESS] Compiling input.c\nclang: error\n", "frontend"),
            "preparation": ("[PROGRESS] Loading input.bc\n", "preparation"),
            "walk": ("[INFO] IR preparation time: 0.01s\n"
                     "[PROGRESS] Checking bound k = 1\n[PROGRESS] Walking main\n", "first walk"),
            "solve": (walk + "[PROGRESS] Solving with Bitwuzla\n", "first solve"),
            "truncated": (walk, "other"),
            "later_walk": (walk + "[PROGRESS] Resuming main\n", "other"),
            "solved": (walk + "[INFO] Solving time: 0.100s (UNSAT)\n", "other"),
            "startup": ("clang: error\n", "other"),
        }
        with tempfile.TemporaryDirectory() as directory:
            archive = str(Path(directory) / "logs.zip")
            with zipfile.ZipFile(archive, "w") as output:
                for name, (log, _) in cases.items():
                    output.writestr(name, log)
            info = stats.ci.Run("example", None, "TIMEOUT", "true", 60.0, 100, None)
            rows = []
            try:
                for name, (_, phase) in cases.items():
                    row = stats.parse((archive, name, "example", name, info))
                    self.assertEqual(row.phase, phase, name)
                    rows.append(row)
                self.assertEqual(rows[3].stage, "walk")
                self.assertFalse(rows[3].solved)
                self.assertTrue(rows[6].solved)
                output = io.StringIO()
                with contextlib.redirect_stdout(output):
                    stats.report(rows, 0)
                self.assertIn("| example | 1 | 1 | 1 | 1 | 3 |", output.getvalue())
            finally:
                stats.ZIPS.pop(archive).close()


if __name__ == "__main__":
    unittest.main()

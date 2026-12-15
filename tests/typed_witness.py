#!/usr/bin/env python3
"""Keep typed validity even where the arithmetic value cancels or is unused."""
from pathlib import Path
import importlib.util
import json
from types import SimpleNamespace
import subprocess
import sys
import tempfile

binary, clang = (str(Path(x).resolve()) for x in sys.argv[1:])
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location(
    "frontend", Path(__file__).resolve().parent.parent / "vereda.py")
frontend = importlib.util.module_from_spec(spec)
spec.loader.exec_module(frontend)
scratch = Path(binary).parent.parent / "scratch"
scratch.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(dir=scratch) as directory:
    root = Path(directory)
    for width in (32, 64):
        hi, lo = (1 << (width - 1)) - 1, -(1 << (width - 1))
        cases = [
            ("(x + 1) - 1 == x", [(0, 1, True), (hi, 1, False)]),
            ("(x - 1) + 1 == x", [(0, 1, True), (lo, 1, False)]),
            ("x * 2 == x + x", [(1, 1, True), (hi, 1, False)]),
            ("-(-x) == x", [(1, 1, True), (lo, 1, False)]),
            ("x % y == 0", [(0, 1, True), (lo, -1, False), (0, 0, False)]),
            ("x / y == 0", [(0, 1, True), (lo, -1, False), (0, 0, False)]),
            ("(x << y) == (x << y)", [(1, 1, True), (-1, 1, False),
                                     (1, width - 2, True), (1, width - 1, False),
                                     (1, width, False), (1, -1, False)]),
            ("(x >> y) == (x >> y)", [(-1, 1, True), (1, width, False)]),
            ("(unsigned long)x + 1UL > (unsigned long)x", [(0, 1, True), (-1, 1, False)]),
            ("((unsigned long)x + 1UL) - 1UL == (unsigned long)x", [(-1, 1, True)]),
            # Promotions use int, not the storage type of the operand.
            ("(unsigned char)x + 1 > (unsigned char)x", [(255, 1, True)]),
            # Untaken operands impose no validity requirement.
            ("0 && (x + 1)", [(hi, 0, False)]),
            ("1 || (x + 1)", [(hi, 0, True)]),
        ]
        for expression, inputs in cases:
            source = root / "claim.c"
            source.write_text("extern unsigned __VERIFIER_nondet_uint(void);\n"
                              "void claim(long x, long y) {\n"
                              "  while (__VERIFIER_nondet_uint()) {}\n}\n")
            witness = root / "claim.yml"
            witness.write_text(json.dumps([{
                "entry_type": "invariant_set", "content": [{"invariant": {
                    "type": "loop_invariant", "format": "c_expression",
                    "location": {"file_name": source.name, "line": 3, "column": 3},
                    "value": expression}}]}]))
            args = SimpleNamespace(clang=clang, I=[], D=[], invariant_witness=str(witness))
            def compile_command(cmd):
                return subprocess.run(cmd, timeout=20).returncode
            # A program's opt-in unsigned-overflow property must not change
            # the defined modular arithmetic of its witness expression.
            flags = [f"-m{width}", "-fsanitize=unsigned-integer-overflow"]
            compiled = list(frontend.compile_markers(args, flags, str(source),
                                                     str(root), compile_command))
            # The frontend deliberately declines division expressions. Exercise
            # remainder's identical typed exceptional cases through that path.
            if " / " in expression:
                assert not compiled
                continue
            assert len(compiled) == 1, expression
            bc = compiled[0].split(":", 1)[1]
            for x, y, expected in inputs:
                result = subprocess.run([binary, str(bc), str(x), str(y), str(int(expected))],
                                        capture_output=True, text=True, timeout=20)
                assert result.returncode == 0, (width, expression, x, y,
                                                result.stdout, result.stderr)

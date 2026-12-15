"""Check relational witness meaning, including the exceptional entry state."""
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import tempfile

frontend, binary, clang = (str(Path(x).resolve()) for x in sys.argv[1:])
fixtures = Path(__file__).parent / "vereda"
scratch = Path(os.environ.get("TMPDIR", str(Path(binary).parent / "scratch")))
scratch.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(dir=scratch) as directory:
    root = Path(directory)
    for width in (32, 64):
        for name, offset in (("kinduction_callee_slot_safe", 1),
                             ("witness_callee_difference_safe", 3)):
            witness = root / "witness.yml"
            result = subprocess.run([
                sys.executable, frontend, "--bin", binary, "--clang", clang,
                f"-m{width}", str(fixtures / (name + ".c")), "--property-file", str(fixtures / "properties/unreach-call.prp"),
                "--k-induction", "--max-k-step", "3", "--witness", str(witness)],
                cwd=root, capture_output=True, text=True, timeout=30)
            assert result.returncode == 0, result.stdout + result.stderr
            predicates = [json.loads(x) for x in re.findall(
                r"^        value: (.*)$", witness.read_text(), re.MULTILINE)]
            assert predicates, witness.read_text()
            conjunction = " && ".join(f"({p})" for p in predicates)
            # Check C semantics rather than depending on expression spelling.
            # Both independent intervals admit (0,0) and (0,100); the new
            # relation must exclude them and retain every reachable header.
            source = root / "probe.c"
            source.write_text("unsigned char u; unsigned short w;\n"
                f"static int accepts(void) {{ return {conjunction}; }}\n"
                "int main(void) {\n"
                "u = 1; w = 0; if (!accepts()) return 1;\n"
                f"for (unsigned i = 0; i <= 100; ++i) {{ u = i; w = i + {offset};"
                " if (!accepts()) return 2; }\n"
                "u = 0; w = 0; if (accepts()) return 3;\n"
                "u = 0; w = 100; return accepts() ? 4 : 0;\n}\n")
            executable = root / "probe"
            subprocess.run([clang, f"-m{width}", str(source), "-o", str(executable)],
                           check=True, timeout=30)
            native = subprocess.run([str(executable)], timeout=30)
            if width == 32 and native.returncode == -signal.SIGSYS and shutil.which("qemu-i386"):
                subprocess.run(["qemu-i386", str(executable)], check=True, timeout=30)
            else:
                native.check_returncode()

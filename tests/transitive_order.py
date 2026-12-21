"""Transitive facts must remove safe checks before the solver sees them."""
from pathlib import Path
import subprocess
import sys

frontend, binary, clang = sys.argv[1:]
suite = Path(frontend).resolve().parent / "tests" / "vereda"
for bits in (32, 64):
    for kind in ("safe", "false"):
        result = subprocess.run(
            [sys.executable, str(Path(frontend).with_name("vereda-wrapper.py")), "--bin", binary, "--clang", clang,
             str(suite / f"transitive_order_{kind}.c"), f"-m{bits}",
             "--property-file", str(suite / "properties" / "unreach-call.prp"),
             "--dump-smt-only"], capture_output=True, text=True, timeout=45)
        assert result.returncode == 0, result.stdout + result.stderr
        folded = "(assert false)" in result.stdout
        assert folded == (kind == "safe"), result.stdout + result.stderr
        if kind == "false":
            assert "bvusubo" in result.stdout, result.stdout
            assert "bvssubo" in result.stdout, result.stdout

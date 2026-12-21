"""Check property translation and bounded public help."""
from importlib.machinery import SourceFileLoader
from pathlib import Path
import subprocess
import sys

frontend, binary = sys.argv[1:]
root = Path(frontend).resolve().parent
wrapper = SourceFileLoader("wrapper", str(root / "vereda-wrapper.py")).load_module()
expected = {
    "ctor-chosen": ("chosen", "unreach-call"),
    "no-data-race": ("main", "no-data-race"),
    "no-overflow": ("main", "no-overflow", "--ub-signed-overflow-check", "--ub-shift-check"),
    "termination": ("main", "termination"),
    "unreach-call": ("main", "unreach-call"),
    "valid-memcleanup": ("main", "valid-memcleanup"),
    "valid-memsafety": ("main", "valid-memsafety"),
}
for prop in (root / "tests/vereda/properties").glob("*.prp"):
    if prop.stem == "unsupported":
        try:
            wrapper.command(["-p", str(prop), "task.c"])
        except SystemExit as exc:
            assert exc.code == 6
        else:
            raise AssertionError("unsupported property accepted")
        continue
    entry, name, *checks = expected[prop.stem]
    for arch in ("32", "64"):
        cmd = wrapper.command(["-p", str(prop), "--arch", arch, "task.c"])
        assert cmd == [sys.executable, str(root / "vereda"), "task.c",
                       "--entry", entry, "--property", name, *checks,
                       "--unlimited-k-steps", "--k-step", "2",
                       "--witness", "witness.yml", "-m" + arch], cmd
    cmd = wrapper.command(["-p", str(prop), "--unwind", "3",
                           "--witness", "explicit.yml", "task.c"])
    assert "--unlimited-k-steps" not in cmd
    assert cmd.count("--witness") == 1
for cmd in ([sys.executable, frontend, "--bin", binary, "--help"], [binary, "--help"]):
    result = subprocess.run(cmd, capture_output=True, text=True, timeout=30)
    assert result.returncode == 0, result.stderr
    assert "--x86-" not in result.stdout and "--print-after" not in result.stdout
    assert len(result.stdout.splitlines()) < 180, result.stdout
result = subprocess.run([binary, "--help-hidden"], capture_output=True, text=True, timeout=30)
assert "--print-after" in result.stdout

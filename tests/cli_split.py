"""Check property translation and bounded public help."""
from importlib.machinery import SourceFileLoader
from pathlib import Path
import subprocess
import sys

frontend, binary = sys.argv[1:]
root = Path(frontend).resolve().parent
sys.path.insert(0, str(root))
from vereda_properties import profile_flags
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
        cmd, prop_name = wrapper.command(["-p", str(prop), "--arch", arch, "task.c"])
        assert prop_name == name
        assert cmd == [sys.executable, str(root / "vereda"), "task.c",
                       "--entry", entry, *profile_flags(name, str(prop)), *checks,
                       "--unlimited-k-steps", "--k-step", "2",
                       "--witness", "witness.yml", "-m" + arch], cmd
    cmd, _ = wrapper.command(["-p", str(prop), "--unwind", "3",
                              "--witness", "explicit.yml", "task.c"])
    assert "--unlimited-k-steps" not in cmd
    assert cmd.count("--witness") == 1
for cmd in ([sys.executable, frontend, "--bin", binary, "--help"], [binary, "--help"]):
    result = subprocess.run(cmd, capture_output=True, text=True, timeout=30, check=False)
    assert result.returncode == 0, result.stderr
    assert "--x86-" not in result.stdout and "--print-after" not in result.stdout
    assert len(result.stdout.splitlines()) < 230, result.stdout
result = subprocess.run([binary, "--help-hidden"], capture_output=True, text=True, timeout=30, check=False)
assert "--print-after" in result.stdout

# The public executable has no competition property selector.
assert "--property " not in result.stdout
import tempfile
with tempfile.TemporaryDirectory() as directory:
    source = Path(directory) / "plain.ll"
    source.write_text("define i32 @main() { ret i32 0 }\n")
    for executable in ([binary], [sys.executable, frontend, "--bin", binary]):
        rejected = subprocess.run(executable + ["--property=unreach-call", str(source)],
                                  capture_output=True, text=True, timeout=30, check=False)
        assert rejected.returncode == 6, rejected
        assert "Unknown command line argument" in rejected.stderr, rejected.stderr

# A named failure call is independent of its defined body and other checks.
with tempfile.TemporaryDirectory() as directory:
    source = Path(directory) / "error-call.ll"
    source.write_text("define void @stop() { ret void }\n"
                      "define i32 @main() { call void @stop() ret i32 0 }\n")
    for extra in ([], ["--k-induction"]):
        failed = subprocess.run([binary, str(source), "--error-call=stop", *extra],
                                capture_output=True, text=True, timeout=30, check=False)
        assert failed.returncode == 1, failed
        assert "FAILED PROPERTY ID: main.assertion.1" in failed.stdout, failed.stdout
        assert "FALSE_REACH" not in failed.stdout

# Repeated callees containing loops are expansion candidates. Their failure
# boundary must survive preparation when the configured name is not reach_error.
with tempfile.TemporaryDirectory() as directory:
    source = Path(directory) / "loop-sink.ll"
    source.write_text("""define void @stop(i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%j, %loop]
  %j = add i32 %i, 1
  %done = icmp eq i32 %j, %n
  br i1 %done, label %end, label %loop
end:
  ret void
}
define i32 @main() {
  call void @stop(i32 2)
  call void @stop(i32 3)
  ret i32 0
}
""")
    failed = subprocess.run([binary, str(source), "--error-call=stop", "--k-induction",
                             "--max-k-step=2"], capture_output=True, text=True, timeout=30, check=False)
    assert failed.returncode == 1, failed.stdout + failed.stderr
    assert "FAILED PROPERTY ID: main.assertion.1" in failed.stdout, failed.stdout

# Earlier diagnostics must not override the final verification status.
assert wrapper.verdict("FAILED CHECK: assertion\nVERIFICATION UNKNOWN: deferred\n",
                       "unreach-call") == "UNKNOWN"
assert wrapper.verdict("FAILED CHECK: assertion\nVERIFICATION SUCCESSFUL\n",
                       "unreach-call") == "TRUE"
assert wrapper.verdict("VERIFICATION SUCCESSFUL\nVERIFICATION FAILED\n",
                       "unreach-call") is None

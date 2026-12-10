#!/usr/bin/env python3
"""Check the memory-only shortcut and its output/option boundaries."""
from pathlib import Path
import subprocess
import sys
import tempfile

binary = sys.argv[1]
proof = "Memory safety follows from fixed stack or local global objects"


def run(source, *flags, code=None, proved=False):
    p = subprocess.run([binary, str(source), *flags], capture_output=True,
                       text=True, timeout=30)
    output = p.stdout + p.stderr
    if code is not None:
        assert p.returncode == code, output
    assert (proof in output) == proved, output
    return output


with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    source = root / "main.ll"
    source.write_text('''target datalayout = "e-p:64:64"
declare i32 @__VERIFIER_nondet_int()
declare void @__vereda_uninitialised(ptr)
define i32 @main() {
entry:
  %a = alloca [4 x i8], align 16
  call void @__vereda_uninitialised(ptr %a)
  %v = call i32 @__VERIFIER_nondet_int()
  store i32 %v, ptr %a, align 4
  br label %loop
loop:
  %x = load i32, ptr %a, align 4
  %y = add i32 %x, 1
  store i32 %y, ptr %a, align 4
  br label %loop
}
''')
    for prop in ("valid-memsafety", "valid-memcleanup"):
        run(source, "--property=" + prop, "--max-k-step=1", code=0, proved=True)
        run(source, "--property=" + prop, "--unwind=1", code=0, proved=True)
    for prop in ("all", "unreach-call", "termination", "valid-free"):
        run(source, "--property=" + prop, "--max-k-step=1")
    common = ["--property=valid-memsafety", "--max-k-step=1"]
    for flags in (["--incremental-bmc", "--no-incremental-bmc"],
                  ["--k-step=0"], ["--incremental-bmc", "--unwind=1"],
                  ["--no-incremental-bmc"], ["--data-race-check"]):
        run(source, *common, *flags, code=6)
    witness = root / "witness.yml"
    run(source, *common, "--witness=" + str(witness), code=0, proved=True)
    # IR without debug info has no source to hash, so no correctness witness either.
    assert not witness.exists() or "violation_sequence" not in witness.read_text()
    run(source, *common, "--witness=-", code=0, proved=True)
    for flags, name in ((["--dump-ir-only"], "ir.ll"),
                        (["--dump-ir-too"], "ir.ll"),
                        (["--dump-smt-only"], "formula.smt2"),
                        (["--dump-smt-too"], "formula.smt2")):
        dump = root / name.replace(".", "_") / flags[0][2:]
        run(source, *common, *flags, "--dump-dir=" + str(dump))
        assert list(dump.glob("*.ll" if name == "ir.ll" else "*.smt2")), flags

    # The old zero-offset proof falls back and cannot discharge this
    # nondeterministic loop at bound one. Its scalar accesses always fit.
    for bits in (32, 64):
        source.write_text('''target datalayout = "e-p:BITS:BITS"
declare i32 @__VERIFIER_nondet_int()
define i32 @main() {
entry:
  %a = alloca [16 x i8], align 8
  %p = getelementptr i8, ptr %a, i64 4
  store volatile i32 0, ptr %p, align 4
  br label %loop
loop:
  %v = load volatile i32, ptr %p, align 4
  %next = add i32 %v, 1
  store volatile i32 %next, ptr %p, align 4
  %choice = call i32 @__VERIFIER_nondet_int()
  %again = icmp ne i32 %choice, 0
  br i1 %again, label %loop, label %exit
exit:
  ret i32 0
}
'''.replace("BITS", str(bits)))
        for prop in ("valid-memsafety", "valid-memcleanup"):
            run(source, "--property=" + prop, "--max-k-step=1", code=0, proved=True)

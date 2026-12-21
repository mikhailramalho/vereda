"""A PDR frame must survive source export and independent induction replay."""
import os
import pathlib
import resource
import subprocess
import sys
import tempfile
import yaml

frontend, binary, clang, suite = sys.argv[1:]
suite = pathlib.Path(suite)

def limit():
    resource.setrlimit(resource.RLIMIT_AS, (8 * 1024**3, 8 * 1024**3))

with tempfile.TemporaryDirectory(prefix="pdr-witness-") as directory:
    temp = pathlib.Path(directory)
    env = {**os.environ, "TMPDIR": directory}
    def run(arguments):
        result = subprocess.run([sys.executable, frontend, "--bin", binary,
                                 "--clang", clang, *arguments], cwd=temp, env=env,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, timeout=120, preexec_fn=limit)
        assert result.returncode == 0, result.stdout
        return result.stdout

    source = str(suite / "pdr_even_safe.c")
    prop = str(suite / "properties/unreach-call.prp")
    output = run([source, "--k-induction", "--max-k-step", "128",
                  "--property-file", prop, "--witness", "frame.yml"])
    assert "Proved by PDR" in output, output
    data = yaml.safe_load((temp / "frame.yml").read_text())
    invariants = [c["invariant"] for entry in data for c in entry.get("content", [])]
    assert len(invariants) == 1 and invariants[0]["type"] == "loop_invariant", data
    assert invariants[0]["location"]["function"] == "main", data
    output = run([source, "--k-induction", "--no-pdr", "--max-k-step", "2",
                  "--property-file", prop, "--invariant-witness", "frame.yml",
                  "--witness", "replayed.yml"])
    assert "Imported 1 witness candidate" in output, output
    assert "Proved by k-induction" in output, output

    # No debug/source names: a valid PDR proof must not emit an empty frame.
    unnamed = temp / "unnamed.ll"
    unnamed.write_text('''
target datalayout = "e-p:64:64"
declare i1 @__VERIFIER_nondet_bool()
declare i32 @__VERIFIER_nondet_uint()
declare void @reach_error()
define i32 @main() {
entry:
  %input = call i32 @__VERIFIER_nondet_uint()
  %init = mul i32 %input, 2
  br label %loop
loop:
  %x = phi i32 [%init, %entry], [%next, %back]
  %again = call i1 @__VERIFIER_nondet_bool()
  br i1 %again, label %body, label %done
body:
  %bad = icmp eq i32 %x, 101
  br i1 %bad, label %error, label %back
back:
  %flipped = xor i32 %x, 2
  %next = mul i32 %flipped, 3
  br label %loop
error:
  call void @reach_error()
  unreachable
done: ret i32 0
}
''')
    output = run([str(unnamed), "--k-induction", "--max-k-step", "128",
                  "--property", "unreach-call", "--witness", "unnamed.yml"])
    assert "Proved by PDR" in output, output
    assert not (temp / "unnamed.yml").exists()

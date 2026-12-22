#!/usr/bin/env python3
"""Evaluate every exported witness predicate at each reachable loop header."""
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
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from vereda_properties import profile_flags  # pylint: disable=wrong-import-position
UNREACH_CALL = str(Path(__file__).resolve().parent / "vereda/properties/unreach-call.prp")
fixture = Path(__file__).parent / "vereda/witness_guarded_safe.c"
scratch = Path(binary).parent / "scratch"
scratch.mkdir(exist_ok=True)


def check_projected(root, width):
    # Only bit 0 reaches the safety check. The other bits still exist
    # in C, even if LLVM discarded them in the loop's recurrence.
    source = fixture.with_name("kinduction_witness_resume_safe.c")
    path = root / f"resume-{width}.yml"
    result = subprocess.run([
        sys.executable, frontend, "--bin", binary, "--clang", clang,
        f"-m{width}", str(source), "--k-induction", *profile_flags("unreach-call", UNREACH_CALL),
        "--witness", str(path)], cwd=root, capture_output=True, text=True, timeout=30)
    assert result.returncode == 0, result.stdout + result.stderr
    lines = source.read_text().splitlines()
    outer = next(i for i, text in enumerate(lines, 1) if "while (" in text)
    predicates = [json.loads(value) for line, value in re.findall(
        r"^          line: (\d+)\n.*?^        value: ([^\n]*)$",
        path.read_text(), re.MULTILINE | re.DOTALL) if int(line) == outer]
    assert predicates, path.read_text()
    condition = " && ".join(f"({p})" for p in predicates)
    # Each counter can independently hold any even value after four
    # iterations. A useful witness must still exclude an odd c0.
    code = """
static int accepts(unsigned c0, unsigned c1, unsigned c2, unsigned c3) {
  return """ + condition + """;
}
int main(void) {
  unsigned values[] = {0, 2, 4, 6, 0xfffffffeu};
  for (unsigned i = 0; i < 625; ++i)
    if (!accepts(values[i%5], values[i/5%5], values[i/25%5], values[i/125]))
      return 1;
  return accepts(1, 4, 4, 4);
}
"""
    cfile = root / "projected.c"
    cfile.write_text(code)
    native = root / "projected"
    subprocess.run([clang, f"-m{width}", str(cfile), "-o", str(native)], check=True)
    run_native(native, width, root)


def run_native(native, width, root):
    result = subprocess.run([str(native)], cwd=root,
                            env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})
    if width == 32 and result.returncode == -signal.SIGSYS and shutil.which("qemu-i386"):
        subprocess.run(["qemu-i386", str(native)], cwd=root, check=True)
    else:
        result.check_returncode()


with tempfile.TemporaryDirectory(dir=scratch) as directory:
    root = Path(directory)
    for width in (32, 64):
        witness = root / "witness.yml"
        result = subprocess.run([
            sys.executable, frontend,
            "--bin", binary, "--clang", clang, f"-m{width}", str(fixture),
            "--k-induction", "--max-k-step", "4", *profile_flags("unreach-call", UNREACH_CALL),
            "--witness", str(witness)], cwd=root, capture_output=True, text=True,
            timeout=30)
        assert result.returncode == 0, result.stdout + result.stderr
        (root / f"run-{width}.log").write_text(result.stdout + result.stderr)
        entries = [(int(line), json.loads(value)) for line, value in re.findall(
            r"^          line: (\d+)\n.*?^        value: ([^\n]*)$",
            witness.read_text(), re.MULTILINE | re.DOTALL)]
        expressions = [value for _, value in entries]
        guarded = [x for x in expressions if x.startswith("!(")]
        assert guarded, witness.read_text()
        later = " && ".join(f"({value})" for line, value in entries
                            if line == max(loc for loc, _ in entries))
        # Havoc can leave j in range and k too small, or select the other
        # modular solution of the doubled equality. Reject both states.
        # The completed first counter i can now appear in these predicates.
        probe = """
static int admitted(int n, int i, int j, int k) {
  return """ + later + """;
}
"""
        # The predicate is inserted before the condition, including the initial
        # zero-trip visit and the final visit after the last body execution.
        lines = fixture.read_text().splitlines()
        for line in {line for line, _ in entries}:
            condition = re.fullmatch(r"\s*while \((.*)\) \{", lines[line - 1])
            assert condition, lines[line - 1]
            checks = "\n".join(f"assert({x});" for loc, x in entries if loc == line)
            lines[line - 1] = ("for (;;) {\n" + checks +
                               f"\nif (!({condition[1]})) break;")
        source = "\n".join(lines).replace("int main(void)", "int checked_main(void)")
        source = "#include <assert.h>\n" + source + probe + """
static int input;
int __VERIFIER_nondet_int(void) { return input; }
void reach_error(void) { __builtin_trap(); }
int main(void) {
  assert(admitted(4, 4, 1, 1));
  assert(!admitted(4, 4, 1, 0));
  assert(!admitted(4, 4, 1, -2147483647));
  int inputs[] = {-2147483647 - 1, -100, -2, -1, 0, 1, 2, 20, 99, 100, 101};
  for (unsigned k = 0; k < sizeof(inputs) / sizeof(inputs[0]); ++k) {
    input = inputs[k];
    assert(checked_main() == 0);
  }
  return 0;
}
"""
        cfile = root / "native.c"
        cfile.write_text(source)
        native = root / "native"
        modes = [[], ["-fsanitize=address,undefined"]] if width == 64 else [[]]
        for flags in modes:
            subprocess.run([clang, f"-m{width}", "-O1", *flags, str(cfile),
                            "-o", str(native)], check=True)
            run_native(native, width, root)
        check_projected(root, width)

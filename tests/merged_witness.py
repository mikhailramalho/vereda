#!/usr/bin/env python3
"""Check merged-exit annotations on reachable visits and spurious later states."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

frontend, binary, clang = (str(Path(x).resolve()) for x in sys.argv[1:])
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from vereda_properties import profile_flags  # pylint: disable=wrong-import-position
UNREACH_CALL = str(Path(__file__).resolve().parent / "vereda/properties/unreach-call.prp")
fixture = Path(__file__).parent / "vereda/witness_merged_safe.c"
sanitize = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    for width in (32, 64):
        witness = root / "witness.yml"
        result = subprocess.run([
            "prlimit", "--as=8589934592", "--", sys.executable, frontend,
            "--bin", binary, "--clang", clang, f"-m{width}", str(fixture),
            "--k-induction", "--max-k-step", "4", *profile_flags("unreach-call", UNREACH_CALL),
            "--witness", str(witness)], cwd=root, capture_output=True,
            text=True, timeout=60, env={**os.environ, "TMPDIR": str(root)})
        assert result.returncode == 0, result.stdout + result.stderr
        entries = [(int(line), json.loads(value)) for line, value in re.findall(
            r"^          line: (\d+)\n.*?^        value: ([^\n]*)$",
            witness.read_text(), re.MULTILINE | re.DOTALL)]
        assert entries, witness.read_text()
        later = " && ".join(f"({p})" for line, p in entries
                            if line == max(loc for loc, _ in entries))
        lines = fixture.read_text().splitlines()
        for line in {line for line, _ in entries}:
            condition = re.fullmatch(r"\s*while \((.*)\) \{", lines[line - 1])
            assert condition, lines[line - 1]
            checks = "\n".join(f"assert({p});" for loc, p in entries if loc == line)
            lines[line - 1] = ("for (;;) {\n" + checks +
                               f"\nif (!({condition[1]})) break;")
        source = "\n".join(lines).replace("int main(void)", "int checked_main(void)")
        source = "#include <assert.h>\n" + source + """
static int admitted(int n, int k, int j) { return """ + later + """; }
static int input, stop, calls;
int __VERIFIER_nondet_int(void) {
  return calls++ == 0 ? input : calls - 2 == stop;
}
void reach_error(void) { __builtin_trap(); }
int main(void) {
  assert(admitted(4, 3, 1)); /* First loop exited early. */
  assert(admitted(4, 1, 1)); /* First loop ran to completion. */
  assert(!admitted(4, 0, 1));
  assert(!admitted(4, -2147483647, 1));
  int inputs[] = {-2147483647 - 1, -1, 0, 1, 2, 3, 4, 17, 100, 1000000,
                  1000001, 2147483647};
  for (unsigned i = 0; i < sizeof(inputs) / sizeof(inputs[0]); ++i)
    for (stop = -1; stop < 6; ++stop) {
      input = inputs[i];
      calls = 0;
      assert(checked_main() == 0);
    }
}
"""
        cfile, native = root / "native.c", root / "native"
        if width == 32:
            # Skip the ILP32 run where the compiler has no 32-bit sanitizer runtime.
            cfile.write_text("int main(void) { return 0; }\n")
            if subprocess.run([clang, "-m32", *sanitize, str(cfile), "-o", str(native)],
                              capture_output=True, timeout=60, check=False).returncode:
                print("skipping -m32 sanitizer run: no 32-bit runtime", flush=True)
                continue
        cfile.write_text(source)
        subprocess.run([clang, f"-m{width}", "-O1", *sanitize, str(cfile), "-o", str(native)],
                       check=True, timeout=60)
        subprocess.run([str(native)], cwd=root, timeout=30, check=True,
                       env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})

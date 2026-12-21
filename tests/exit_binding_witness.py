#!/usr/bin/env python3
"""Replay exit bindings and their exported predicates under both sanitizers."""
import json
import os
from pathlib import Path
import re
import resource
import shutil
import signal
import subprocess
import sys
import tempfile

frontend, binary, clang = (str(Path(x).resolve()) for x in sys.argv[1:])
fixtures = Path(__file__).parent / "vereda"
scratch = Path(binary).parent / "scratch"
scratch.mkdir(exist_ok=True)


def limit_verifier():
    resource.setrlimit(resource.RLIMIT_AS, (8 * 1024**3, 8 * 1024**3))


harness = r"""
#undef main
#include <stdlib.h>
static unsigned seed, limit, calls;
unsigned __VERIFIER_nondet_uint(void) {
  if (calls++ == 0) return seed;
  return calls <= limit;
}
void reach_error(void) { exit(7); }
int main(void) {
  unsigned seeds[] = {0, 1, 298, 299, 0xffffffffu};
  for (unsigned s = 0; s < 5; ++s)
    for (limit = 0; limit <= 12; ++limit) {
      seed = seeds[s];
      calls = 0;
      sample_main();
    }
  return 0;
}
"""

with tempfile.TemporaryDirectory(dir=scratch) as directory:
    root = Path(directory)
    for family in ("callee_exit", "inner_exit"):
        for failing in (False, True):
            source = fixtures / f"witness_{family}_{'false' if failing else 'safe'}.c"
            for width in (32, 64):
                witness = root / "witness.yml"
                run = subprocess.run([
                    sys.executable, str(Path(frontend).with_name("vereda-wrapper.py")), "--bin", binary, "--clang", clang,
                    f"-m{width}", str(source), "--k-induction", "--max-k-step",
                    "320" if failing and family == "inner_exit" else "4",
                    "--no-summarize-array-loops", "--property-file",
                    str(fixtures / "properties/unreach-call.prp"),
                    "--witness", str(witness)], capture_output=True, text=True,
                    timeout=30, preexec_fn=limit_verifier,
                    env={**os.environ, "TMPDIR": str(root)})
                assert run.returncode == int(failing), run.stdout + run.stderr
                lines = source.read_text().splitlines()
                if not failing:
                    entries = [(int(line), json.loads(value)) for line, value in re.findall(
                        r"^          line: (\d+)\n.*?^        value: ([^\n]*)$",
                        witness.read_text(), re.MULTILINE | re.DOTALL)]
                    later = max(i for i, line in enumerate(lines, 1) if "while (" in line)
                    name = "n" if family == "callee_exit" else "counter"
                    assert any(loc == later and f"long long){name})" in value
                               for loc, value in entries), witness.read_text()
                    # Evaluate every emitted predicate on every header visit,
                    # including zero trips and the final condition visit.
                    for loc in {loc for loc, _ in entries}:
                        match = re.fullmatch(r"(\s*)while \((.*)\) (.*)", lines[loc - 1])
                        assert match, lines[loc - 1]
                        checks = "\n".join(f"assert({value});" for at, value in entries if at == loc)
                        body = match[3]
                        lines[loc - 1] = ("for (;;) {\n" + checks +
                            f"\nif (!({match[2]})) break;\n" +
                            ("" if body == "{" else body + "\n}"))
                code = root / "native.c"
                code.write_text("#include <assert.h>\n#define main sample_main\n" +
                                "\n".join(lines).replace(
                                    "run(__VERIFIER_nondet_uint()); }",
                                    "run(__VERIFIER_nondet_uint()); return 0; }") + "\n" + harness)
                native = root / "native"
                # The downloaded LLVM distribution has no i386 compiler-rt.
                # gcc-multilib supplies the compatible ASan/UBSan runtimes.
                runtime = ["-fno-sanitize-link-runtime", "-lasan", "-lubsan"] if width == 32 else []
                compiled = subprocess.run([clang, f"-m{width}", "-fsanitize=address,undefined",
                                "-fno-sanitize-recover=all", str(code), "-o", str(native), *runtime],
                               timeout=30, capture_output=True, text=True)
                assert compiled.returncode == 0, compiled.stdout + compiled.stderr
                result = subprocess.run([str(native)], capture_output=True, text=True,
                                        timeout=30, env={**os.environ,
                                                        "ASAN_OPTIONS": "detect_leaks=0"})
                if width == 32 and result.returncode == -signal.SIGSYS and shutil.which("qemu-i386"):
                    print(f"{source.stem} -m{width}: native SIGSYS; replaying with qemu-i386", flush=True)
                    result = subprocess.run(["qemu-i386", str(native)], capture_output=True,
                                            text=True, timeout=30, env={**os.environ,
                                                                      "ASAN_OPTIONS": "detect_leaks=0"})
                assert result.returncode == (7 if failing else 0), result.stdout + result.stderr
                assert not result.stderr, result.stderr
                print(f"{source.stem} -m{width}: verdict and ASan+UBSan replay agree", flush=True)

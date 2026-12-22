#!/usr/bin/env python3
"""Execute emitted pointer predicates at every header, including the exit visit."""
import argparse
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

parser = argparse.ArgumentParser()
parser.add_argument("frontend", type=Path)
parser.add_argument("binary", type=Path)
parser.add_argument("clang", type=Path)
parser.add_argument("--native-clang", type=Path)
parser.add_argument("--sanitize32", action="store_true",
                    help="require the 32-bit sanitizer runtime instead of skipping if absent")
args = parser.parse_args()
frontend, binary, clang = (str(p.resolve()) for p in
                           (args.frontend, args.binary, args.clang))
native_clang = str((args.native_clang or args.clang).resolve())
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from vereda_properties import profile_flags  # pylint: disable=wrong-import-position
UNREACH_CALL = str(Path(__file__).resolve().parent / "vereda/properties/unreach-call.prp")
fixtures = Path(__file__).parent / "vereda"
scratch = Path(binary).parent / "scratch"
scratch.mkdir(exist_ok=True)


def run(command, **kwargs):
    return subprocess.run(command, capture_output=True, text=True, timeout=45, **kwargs)


def verifier_limit():
    resource.setrlimit(resource.RLIMIT_AS, (8 * 1024**3, 8 * 1024**3))


with tempfile.TemporaryDirectory(dir=scratch) as directory:
    root = Path(directory)
    for width in (32, 64):
        for name in ("safe", "late_safe", "false"):
            safe = name != "false"
            fixture = fixtures / f"witness_pointer_set_{name}.c"
            witness = root / "witness.yml"
            result = run(["python3", frontend, "--bin", binary, "--clang", clang,
                          f"-m{width}", str(fixture.resolve()), "--k-induction",
                          "--max-k-step", "4", *profile_flags("unreach-call", UNREACH_CALL),
                          "--witness", str(witness)], cwd=root, preexec_fn=verifier_limit)
            assert result.returncode == (0 if safe else 1), result.stdout + result.stderr
            text = fixture.read_text()
            if safe:
                values = [json.loads(value) for value in re.findall(
                    r"^        value: (.*)$", witness.read_text(), re.MULTILINE)]
                pointer_values = [value for value in values
                                  if "4ULL" in value and "other" in value and
                                  "((void *)0)" in value]
                assert any("cursor" in value for value in pointer_values), values
                assert any("slot" in value for value in pointer_values), values
                # Every native iteration checks the actual exported expressions
                # before evaluating the loop condition, even on a zero-trip exit.
                condition = " && ".join(f"({value})" for value in values)
                text = text.replace("while (__VERIFIER_nondet_uint()) {",
                                    f"for (;;) {{ assert({condition});\n"
                                    "if (!__VERIFIER_nondet_uint()) break;")
                probe = ("int *cursor = &outside; slot = &other;\n"
                         f"assert(!({condition}));\n"
                         "cursor = array + 1; slot = &outside;\n"
                         f"assert(!({condition}));\n")
                driver = ("for (sequence = 0; sequence < 4096; ++sequence) {\n"
                          "calls = 0; assert(checked_main() == 0); }\n" + probe)
            else:
                assert 'entry_type: "violation_sequence"' in witness.read_text()
                # init, enter, choose the second branch, select outside, enter.
                driver = "sequence = 26; calls = 0; checked_main(); return 1;\n"
            text = text.replace("int main(void)", "int checked_main(void)")
            source = root / "native.c"
            source.write_text("#include <assert.h>\n#include <stdlib.h>\n" + text + """
static unsigned sequence, calls;
unsigned __VERIFIER_nondet_uint(void) {
  return calls < 12 ? ((sequence >> calls++) & 1u) : 0;
}
void reach_error(void) { _Exit(77); }
int main(void) {
""" + driver + "\nreturn 0;\n}\n")
            native = root / "native"
            # Some LLVM distributions ship only the host sanitizer runtime.
            flags = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
            compiled = run([native_clang, f"-m{width}", "-std=c11", "-O1", *flags,
                            str(source), "-o", str(native)])
            if width == 32 and not args.sanitize32 and compiled.returncode and re.search(
                    r"(?:cannot find|no such file or directory).*?(?:libclang_rt|libasan|libubsan)",
                    compiled.stderr, re.IGNORECASE):
                print(f"m32 {name}: verifier agrees; sanitizer runtime unavailable, "
                      "skipping native sanitizer run")
                continue
            assert compiled.returncode == 0, compiled.stdout + compiled.stderr
            env = {**os.environ, "ASAN_OPTIONS": "detect_leaks=0"}
            executed = run([str(native)], cwd=root, env=env)
            if width == 32 and executed.returncode == -signal.SIGSYS and shutil.which("qemu-i386"):
                executed = run(["qemu-i386", str(native)], cwd=root, env=env)
            assert executed.returncode == (0 if safe else 77), executed.stdout + executed.stderr
            assert not executed.stderr, executed.stderr
            print(f"m{width} {name}: verifier and native agree"
                  + (" (ASan+UBSan)" if flags else ""))

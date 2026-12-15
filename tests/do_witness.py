"""Pin entry bindings independently of the verdict, and execute the C twins."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import resource
import shutil
import signal

import yaml

frontend, binary, clang, width = sys.argv[1:]
frontend, binary, clang = (str(Path(p).resolve()) for p in (frontend, binary, clang))
fixtures = Path(__file__).parent / "fixtures/do_witness"
scratch = Path(binary).parent / "scratch"
scratch.mkdir(exist_ok=True)


def verifier_limit():
    resource.setrlimit(resource.RLIMIT_AS, (8 * 1024**3, 8 * 1024**3))


def run(command, root, expected=0, verifier=False, native=False):
    result = subprocess.run(command, cwd=root, capture_output=True, text=True, timeout=30,
                            env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0", "TMPDIR": str(root)},
                            preexec_fn=verifier_limit if verifier else None)
    if native and width == "-m32" and result.returncode == -signal.SIGSYS and shutil.which("qemu-i386"):
        print("32-bit native execution denied by SIGSYS; checking with qemu-i386", flush=True)
        return run(["qemu-i386"] + command, root, expected)
    assert result.returncode == expected, result.stdout + result.stderr
    assert "runtime error:" not in result.stderr and "ERROR: AddressSanitizer" not in result.stderr
    return result.stdout + result.stderr


with tempfile.TemporaryDirectory(dir=scratch) as directory:
    root = Path(directory)
    driver = root / "native.c"
    driver.write_text("""#include <stdlib.h>
static unsigned input;
unsigned __VERIFIER_nondet_uint(void) { return input; }
void reach_error(void) { exit(1); }
extern int verified_main(void);
int main(void) {
  unsigned inputs[] = {18u, 0u, 2u, 20u, 22u, ~1u};
  for (unsigned i = 0; i < sizeof(inputs)/sizeof(inputs[0]); ++i) {
    input = inputs[i];
    if (verified_main()) return 2;
  }
  return 0;
}
""")
    for failed in (False, True):
        fixture = fixtures / ("false.c" if failed else "safe.c")
        original = fixture.read_text()
        # Exercise a predecessor loop, a statement body, and the equivalent
        # while form as well as the exact symbolic do-loop from #1847.
        for form in ("do", "sequential", "statement", "while"):
            source = original
            if form == "sequential":
                source = source.replace("  do {", "  while (x < 10) x += 2;\n  do {")
            elif form == "statement":
                source = source.replace("do {\n    x +=", "do\n    x +=").replace("  } while", "  while")
            elif form == "while":
                source = source.replace("  do {", "  while (x < 20) {").replace("  } while (x < 20);", "  }")
            cfile = root / "main.c"
            cfile.write_text(source)
            line = next(i for i, s in enumerate(source.splitlines(), 1)
                        if ("  do" in s if form != "while" else "  while" in s))
            inv = dict(type="loop_invariant", location=dict(file_name="main.c", line=line,
                       column=3, function="main"), value="x%2u==0", format="c_expression")
            witness = root / "input.yml"
            witness.write_text(yaml.safe_dump([dict(entry_type="invariant_set",
                                                   content=[dict(invariant=inv)])]))
            output = run([sys.executable, frontend, "--bin", binary, "--clang", clang, width,
                          str(cfile), "--property", "unreach-call", "--k-induction",
                          "--max-k-step", "4", "--invariant-witness", str(witness)],
                         root, int(failed), verifier=True)
            assert "Imported witness entry 1 claim 1" in output, output
            assert "Imported 1 witness candidate\n" in output, output
            assert "VERIFICATION " + ("FAILED" if failed else "SUCCESSFUL") in output, output
            (root / f"{form}-{failed}.log").write_text(output)
            # A concrete execution supplies an independent witness for the
            # false twin and checks the safe twin under both sanitizers.
            # Start within the while form's body as well.
            obj, native = root / "main.o", root / "native"
            flags = [clang, width, "-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
            run(flags + ["-Dmain=verified_main", "-c", str(cfile), "-o", str(obj)], root)
            # The LLVM release archive lacks an i386 compiler-rt. Use the
            # sanitizer runtimes supplied by gcc-multilib for that target.
            runtime = ["-fno-sanitize-link-runtime", "-lasan", "-lubsan"] if width == "-m32" else []
            run(flags + [str(driver), str(obj)] + runtime + ["-o", str(native)], root)
            run([str(native)], root, int(failed), native=True)
            print(f"{width} {form} {'FAILED' if failed else 'SUCCESSFUL'}: imported; sanitizer execution agreed",
                  flush=True)

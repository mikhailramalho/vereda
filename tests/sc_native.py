"""Compile every SC acceptance case with sanitizers and replay a forced schedule."""
import os
from pathlib import Path
import resource
import re
import subprocess
import sys
import tempfile

clang = sys.argv[1]
# ASan reserves a large virtual address range; this native-only test is exempt
# from the verifier's address-space cap inherited from a suite controller.
_, hard = resource.getrlimit(resource.RLIMIT_AS)
resource.setrlimit(resource.RLIMIT_AS, (hard, hard))
sources = Path(__file__).parent / "vereda"
with tempfile.TemporaryDirectory(prefix="sc-native-") as temp:
    for source in sorted(sources.glob("sc_*.c")):
        exe = str(Path(temp) / source.stem)
        subprocess.run([clang, "-DVEREDA_NATIVE", "-g", "-fsanitize=address,undefined",
                        "-pthread", str(source), "-o", exe], check=True, timeout=30)
        result = subprocess.run([exe], capture_output=True, text=True, timeout=10, cwd=temp,
                                env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                     "ASAN_OPTIONS": "detect_leaks=0"})
        expected = 42 if source.stem.endswith("_false") else 0
        assert result.returncode == expected, (source.name, result.returncode, result.stderr)
        assert "Sanitizer" not in result.stderr, (source.name, result.stderr)
        print(source.name, "native", result.returncode)

    # The imported atomic-char increment is a load followed by a store. Force
    # both reads before either store, retaining its original callback body.
    source = sources.parent / "esbmc-unix" / "github_9441_atomic_narrow_rmw_fail.c"
    ir = Path(temp) / "narrow.ll"
    subprocess.run([clang, "-S", "-emit-llvm", "-O0", "-g", "-fsanitize=address,undefined",
                    "-pthread", str(source), "-o", str(ir)], check=True, timeout=30)
    lines = ir.read_text().splitlines()
    inside = False
    inserted = 0
    rewritten = []
    declared = False
    for line in lines:
        if line.startswith("define ") and not declared:
            rewritten.append("declare void @native_after_read()")
            declared = True
        if re.match(r"define .*@t\(", line):
            inside = True
        rewritten.append(line)
        if inside and re.search(r"load atomic i8, ptr @c seq_cst", line):
            rewritten.append("  call void @native_after_read()")
            inserted += 1
        if line == "}":
            inside = False
    assert inserted == 1, "expected exactly one atomic-char read in the imported worker"
    ir.write_text("\n".join(rewritten) + "\n")
    hooks = Path(temp) / "narrow_hooks.c"
    hooks.write_text(r"""
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
extern _Atomic char c;
static pthread_barrier_t reads;
__attribute__((constructor)) static void prepare(void) {
  if (pthread_barrier_init(&reads, 0, 2)) _Exit(44);
}
void native_after_read(void) { pthread_barrier_wait(&reads); }
__attribute__((noreturn)) void __assert_fail(const char *expr, const char *file,
                                           unsigned line, const char *function) {
  _Exit(atomic_load(&c) == 1 ? 42 : 43);
}
""")
    exe = str(Path(temp) / "narrow")
    subprocess.run([clang, "-g", "-fsanitize=address,undefined", "-pthread", str(ir),
                    str(hooks), "-o", exe], check=True, timeout=30)
    result = subprocess.run([exe], capture_output=True, text=True, timeout=10, cwd=temp,
                            env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                 "ASAN_OPTIONS": "detect_leaks=0"})
    assert result.returncode == 42, (source.name, result.returncode, result.stderr)
    assert "Sanitizer" not in result.stderr, (source.name, result.stderr)
    print(source.name, "native forced lost update", result.returncode)

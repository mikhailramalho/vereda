"""Native sanitizer agreement for the scalar PDR C regressions."""
import pathlib
import os
import signal
import subprocess
import sys
import tempfile

clang, suite = sys.argv[1:]
suite = pathlib.Path(suite)
with tempfile.TemporaryDirectory(prefix="pdr-native-") as temp:
    directory = pathlib.Path(temp)
    harness = directory / "builtins.c"
    harness.write_text('''
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned count;
  return ++count < 512 ? 1 : 0;
}
#ifndef NATIVE_PDR_INPUT
#define NATIVE_PDR_INPUT 50
#endif
#ifndef NATIVE_PDR_STEPS
#define NATIVE_PDR_STEPS 256
#endif
unsigned char __VERIFIER_nondet_uchar(void) { return NATIVE_PDR_INPUT; }
_Bool __VERIFIER_nondet_bool(void) {
  static unsigned count;
  return count++ < NATIVE_PDR_STEPS;
}
void reach_error(void) { __builtin_trap(); }
''')
    for name, safe in [("pdr_correlated_safe", True),
                       ("pdr_symbolic_init_safe", True),
                       ("pdr_reachable_false", False),
                       ("pdr_bypass_pathcond_false", False),
                       ("pdr_bypass_suffix_false", False),
                       ("pdr_even_safe", True),
                       ("pdr_deep_wrap_false", False),
                       ("pdr_deep_exit_false", False),
                       ("pdr_deep_wide_false", False)]:
        binary = directory / name
        inputs = ["-DNATIVE_PDR_INPUT=0", "-DNATIVE_PDR_STEPS=1000"] if name == "pdr_deep_exit_false" else []
        subprocess.run([clang, *inputs, "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                        str(suite / (name + ".c")), str(harness), "-o", str(binary)],
                       check=True, timeout=30)
        result = subprocess.run([str(binary)], capture_output=True, timeout=10,
                                cwd=directory,
                                env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})
        assert (result.returncode == 0) == safe, (name, result.returncode, result.stderr)
        if not safe:
            assert result.returncode == -signal.SIGILL, (name, result.returncode, result.stderr)

#!/usr/bin/env python3
"""A call through a pointer the program also reads elsewhere is checked only
under pointer checks; a pointer loaded only to be called is never checked, and
its load is not kept in prepared IR."""
import pathlib
import re
import subprocess
import sys
import tempfile

frontend, binary, clang = sys.argv[1:]
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent))
from vereda_properties import profile_flags  # pylint: disable=wrong-import-position
sources = [
    "extern int (*target)(void); int main(void) { return target(); }",
    "extern int (*target)(void); int main(void) { int (*f)(void) = target; return f ? f() : 0; }",
    """#include <setjmp.h>
#include <stdlib.h>
extern int (*target)(void);
extern void (*handler)(void);
jmp_buf env;
int main(void) {
  atexit(handler);
  if (!setjmp(env)) return target();
  return 0;
}
""",
]
policies = [([], True), (["--ub-pointer-check=false"], False),
            (profile_flags("unreach-call"), False),
            (profile_flags("no-overflow"), False)]
with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    for number, source in enumerate(sources):
        fixture = root / f"case{number}.c"
        fixture.write_text(source)
        for run, (flags, enabled) in enumerate(policies):
            dump = root / f"dump{number}-{run}"
            command = [sys.executable, frontend, "--bin", binary, "--clang", clang,
                       str(fixture), "--dump-ir-only", "--dump-dir", str(dump)] + flags
            result = subprocess.run(command, capture_output=True, text=True, timeout=30)
            assert result.returncode == 0, result.stdout + result.stderr
            ir = "\n".join(p.read_text() for p in dump.glob("*.ll"))
            assert ir, result.stdout + result.stderr
            present = "call void @__vereda_check_call(" in ir
            assert present == (enabled and number == 1), (number, flags, ir)
            if number == 0:
                assert not re.search(r"^@target\s*=|load ptr, ptr @target", ir, re.M), ir

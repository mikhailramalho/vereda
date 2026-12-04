#!/usr/bin/env python3
"""A run stopped by a time limit must show the stage it was in: the driver's
progress lines reach the output as they are printed, not only at the next
walk (#815). The run asks the solver to factor a prime and is killed as soon as
"Solving with" arrives, or after 60 s."""
import os
import pathlib
import select
import signal
import subprocess
import sys
import tempfile
import time

frontend, binary, clang = sys.argv[1:]
SOURCE = """extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long x = __VERIFIER_nondet_ulong(), y = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(x > 1 && y > 1 && x < 4294967296UL && y < 4294967296UL);
  __VERIFIER_assert(x * y != 9223372036854775783UL);
  return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    source = pathlib.Path(tmp, "factor.c")
    source.write_text(SOURCE)
    run = subprocess.Popen([sys.executable, frontend, "--bin", binary, "--clang", clang,
                            str(source), "--unwind", "1"],
                           stdout=subprocess.PIPE, start_new_session=True)
    out, solving, deadline = b"", False, time.monotonic() + 60
    try:
        while not solving and time.monotonic() < deadline:
            if select.select([run.stdout], [], [], 1)[0]:
                chunk = os.read(run.stdout.fileno(), 4096)
                if not chunk:
                    break
                out += chunk
                solving = b"[PROGRESS] Solving with" in out
    finally:
        alive = run.poll() is None
        os.killpg(run.pid, signal.SIGKILL)
        run.wait()
    text = out.decode(errors="replace")
    assert solving, "no 'Solving with' line while the run was going:\n" + text
    assert alive, "the run ended before the check; the query is too easy:\n" + text

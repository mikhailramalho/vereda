#!/usr/bin/env python3
"""Running out of memory anywhere ends the run with "vereda: out of memory" and exit 6
(#384). Bitwuzla allocates its nodes with calloc and throws std::bad_alloc itself when
that fails, which the new-handler never sees: before the fix, some of these limits ended
with "terminate called after throwing an instance of 'std::bad_alloc'"."""
from pathlib import Path
import resource
import re
import subprocess
import sys
import tempfile

frontend, binary, clang = sys.argv[1:]

# The walk needs about 400 MB, so the limits below run out during it; a run
# that fits (if the walk ever needs less) must still end normally.
PROGRAM = """extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned a[64], s = 0;
  for (int i = 0; i < 64; i++)
    a[i] = __VERIFIER_nondet_uint();
  for (unsigned n = 0; n < 100000; n++)
    s = s * 31 + a[(s ^ n) % 64];
  __VERIFIER_assert(s != 7);
  return 0;
}
"""

def check_oom(run, mb):
    failure = (mb, run.returncode, run.stderr[-300:])
    assert run.returncode == 6, failure
    assert "vereda: out of memory" in run.stderr, failure
    peaks = re.findall(r"^\[INFO\] Peak memory: (\d+) MB$",
                       run.stderr, re.MULTILINE)
    assert len(peaks) == 1, (failure, run.stderr)
    # Read the binary's RUSAGE_SELF report, never the largest earlier
    # child (which includes clang). Resident pages fit within RLIMIT_AS.
    assert 0 < int(peaks[0]) <= mb, (failure, peaks)
    assert "Peak memory:" not in run.stdout, (failure, run.stdout[-300:])


with tempfile.TemporaryDirectory() as tmp:
    source = Path(tmp) / "big.c"
    source.write_text(PROGRAM)
    subprocess.run([sys.executable, frontend, "--bin", binary, "--clang", clang, "--keep-ir", "--dump-ir-only",
                    str(source)], check=True, capture_output=True)
    out_of_memory = 0
    dump_checked = False
    for mb in range(200, 370, 10):
        limit = mb << 20
        command = [binary, f"{source}.ll", "--no-summarize-array-loops",
                   "--no-incremental-bmc"]

        def execute(flags):
            return subprocess.run(command + flags, capture_output=True, text=True,
                                  timeout=60, check=False,
                                  preexec_fn=lambda: resource.setrlimit(
                                      resource.RLIMIT_AS, (limit, limit)))

        run = execute([])
        failure = (mb, run.returncode, run.stderr[-300:])
        assert "terminate called" not in run.stderr, failure
        if run.returncode == 6:
            check_oom(run, mb)
            out_of_memory += 1
            if not dump_checked and "Walk time:" not in run.stdout:
                # Dump-only exits after walking, so the same failed walk must
                # still report OOM on stderr, without statistics in stdout.
                check_oom(execute(["--dump-smt-only"]), mb)
                dump_checked = True
        else:
            assert run.returncode in (0, 1, 2), failure
    assert out_of_memory, "no limit ran out of memory: raise the walk's size"
    assert dump_checked, "no limit exhausted memory before the walk finished"

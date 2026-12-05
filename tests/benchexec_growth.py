#!/usr/bin/env python3
"""Growth fits use completed solver timings, including measured zeros."""
import math
from pathlib import Path
import sys
import tempfile
import types
from unittest.mock import patch
import zipfile

# Log parsing uses ci's result classification, not its YAML task discovery.
# Keep this regression independent of the optional BenchExec YAML dependency.
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "contrib/benchexec"))
with patch.dict(sys.modules, {"yaml": types.ModuleType("yaml")}):
    import stats


def parsed(last):
    lines = []
    for k, duration in zip((1, 3, 5, 7, 9), (0.001, 0.104, 8.039, 31.905, last)):
        lines += [f"[PROGRESS] Checking bound k = {k}",
                  "[PROGRESS] Walking main",
                  "[INFO] Walk time: 0.100s (2 checks, 3 symbols, peak memory 30 MB)"]
        if duration == "not-started":
            continue
        if duration == "defer":
            lines.append("[INFO] Deferring unwinding-only solve until bound 10")
            continue
        if duration != "skip":
            lines.append("[PROGRESS] Solving with Bitwuzla")
            if duration == "partial":
                lines += ["[INFO] Solving time: 0.", "VERIFICATION UNKNOWN"]
                continue
            if duration is not None:
                lines.append(f"[INFO] Solving time: {duration:.3f}s (peak memory 30 MB)")
        if duration is not None:
            lines.append(f"[INFO] Bound {k} too small: unwinding assertion")
    with tempfile.TemporaryDirectory() as directory:
        archive = str(Path(directory) / "logs.zip")
        with zipfile.ZipFile(archive, "w") as output:
            output.writestr("run.log", "\n".join(lines) + "\n")
        info = stats.ci.Run("ReachSafety-ECA", "error", "TIMEOUT",
                            "false", 60.0, 1024, None)
        try:
            return stats.parse((archive, "run.log", info.set, "sample.yml", info))
        finally:
            stats.ZIPS.pop(archive).close()


pending = parsed(None)
not_started = parsed("not-started")
partial = parsed("partial")
completed_zero = parsed(0.0)
skipped_query = parsed("skip")
deferred_query = parsed("defer")
assert pending.solve_exp is None, pending
assert not_started.solve_exp is None, not_started
assert partial.solve_exp is None, partial
assert completed_zero.solve_exp is not None, completed_zero
assert skipped_query.solve_exp == completed_zero.solve_exp
assert deferred_query.solve_exp == completed_zero.solve_exp
assert pending.walk_exp == completed_zero.walk_exp
assert pending.steps == completed_zero.steps == 5
assert pending.cut == "solve"
assert math.isclose(pending.solve, 40.049)
assert math.isclose(pending.solve, completed_zero.solve)
# A missing intermediate duration also makes later cumulative times unknown.
assert stats.exponent([1, 3, 5, 7, 9], [0.2, 0.4, None, 3.0, 4.0]) is None
assert (stats.exponent([1, 3, 5, 7, 9], [0.2, 0.4, 0.8, 1.6, None]) ==
        stats.exponent([1, 3, 5, 7], [0.2, 0.4, 0.8, 1.6]))

#!/usr/bin/env python3
"""Runs that stop before walking still expose their own peak to the stats reader."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import run

frontend, binary, clang = sys.argv[1:]
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from vereda_properties import profile_flags  # pylint: disable=wrong-import-position
with tempfile.TemporaryDirectory() as directory:
    source = Path(directory) / "main.ll"
    source.write_text("define i32 @main() { ret i32 0 }\n")
    for flags, status, verdict in (
            (profile_flags("termination"), 0, "SUCCESSFUL"),
            (profile_flags("no-overflow"), 0, "SUCCESSFUL"),
            (["--entry", "missing"], 6, None),
            ([], 0, "SUCCESSFUL")):
        result = subprocess.run([binary, str(source), *flags], text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                timeout=30)
        output = result.stdout
        assert result.returncode == status, output
        peaks = re.findall(r"^\[INFO\] Peak memory: (\d+) MB$", output, re.M)
        assert len(peaks) == 1 and int(peaks[0]) > 0, output
        assert run.numbers(output)[2] == int(peaks[0]), output
        assert len(re.findall(r"^\[INFO\] Total time: \d+\.\d{3}s$", output, re.M)) == 1, output
        if flags:
            assert "Walk time:" not in output and "Solving time:" not in output, output
        if verdict:
            assert run.verdicts(output) == [verdict], output
    # Keep the new statistic out of stdout dumps. The IR after its existing
    # progress preamble must still parse.
    for flag in ("--dump-ir-only", "--dump-smt-only"):
        result = subprocess.run([binary, str(source), flag, "--unwind", "1"],
                                text=True, stdout=subprocess.PIPE,
                                stderr=subprocess.PIPE, timeout=30)
        assert result.returncode == 0, result.stderr
        assert "Peak memory:" not in result.stdout, result.stdout
        assert "Total time:" not in result.stdout, result.stdout
        if flag == "--dump-ir-only":
            parsed = subprocess.run([clang, "-x", "ir", "-c", "-o",
                                     str(Path(directory) / "main.o"), "-"],
                                    input=result.stdout[result.stdout.index("; ModuleID"):], text=True,
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                    timeout=30)
            assert parsed.returncode == 0, parsed.stderr
        else:
            assert "(check-sat" in result.stdout, result.stdout
    source.write_text("invalid IR\n")
    result = subprocess.run([binary, str(source)], text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=30)
    assert result.returncode == 6, result.stdout
    assert run.numbers(result.stdout)[2] > 0, result.stdout

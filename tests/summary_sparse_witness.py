"""Bound summary witness cost and replay its waypoints in sanitized C executions."""
import os
from pathlib import Path
import resource
import signal
import subprocess
import sys
import tempfile

import yaml

frontend, binary, clang = (str(Path(p).resolve()) for p in sys.argv[1:])
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from vereda_properties import profile_flags  # pylint: disable=wrong-import-position
UNREACH_CALL = str(Path(__file__).resolve().parent / "vereda/properties/unreach-call.prp")
fixtures = Path(__file__).parent / "vereda"
scratch = Path(binary).parent / "scratch"
scratch.mkdir(exist_ok=True)


def limit_verifier():
    resource.setrlimit(resource.RLIMIT_AS, (8 * 1024**3, 8 * 1024**3))


def run(cmd, **kwargs):
    with subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          text=True, start_new_session=True, **kwargs) as process:
        try:
            stdout, stderr = process.communicate(timeout=45)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            stdout, stderr = process.communicate()
            raise AssertionError(f"Timed out: {cmd}\n{stdout}\n{stderr}")
        return subprocess.CompletedProcess(cmd, process.returncode, stdout, stderr)


samples = [
    "witness_summary_large_false", "witness_summary_false",
    "witness_summary_conditional_false", "witness_summary_macro_false",
    "witness_summary_inside_false", "witness_summary_reused_site_false",
    "witness_int64_min",
] + [p.stem for p in sorted(fixtures.glob("witness_review_*.c"))]
with tempfile.TemporaryDirectory(dir=scratch) as directory:
    root = Path(directory)
    for name in samples:
        source = fixtures / (name + ".c")
        witness = root / (name + ".yml")
        result = run([sys.executable, frontend, "--bin", binary, "--clang", clang,
                      str(source.resolve()), "--unwind", "1", *profile_flags("unreach-call", UNREACH_CALL),
                      "--witness", str(witness)], cwd=root, preexec_fn=limit_verifier,
                     env={**os.environ, "TMPDIR": str(root)})
        assert result.returncode == 1, (name, result.stdout, result.stderr)
        if name == "witness_summary_large_false":
            assert witness.stat().st_size < 12000, witness.stat().st_size
        data = yaml.safe_load(witness.read_text())
        waypoints = [s["segment"][0]["waypoint"] for e in data
                     if e["entry_type"] == "violation_sequence" for s in e["content"]]
        assert waypoints[-1]["type"] == "target", waypoints
        returns = [w for w in waypoints if w["type"] == "function_return"]
        lines = ",".join(str(w["location"]["line"]) for w in returns) or "0"
        values = ",".join("(unsigned long long)(" + w["constraint"]["value"].split("==", 1)[1] + ")"
                          for w in returns) or "0"
        # Each nondet call consumes the next return waypoint at its line,
        # otherwise it returns zero. No hand-picked existential completion
        # supplies the choices the witness omitted.
        prefix = f"""#include <stdlib.h>
static const unsigned lines[] = {{{lines}}};
static const unsigned long long values[] = {{{values}}};
static unsigned next;
static unsigned long long nondet(unsigned line) {{
  if (next < {len(returns)} && lines[next] == line) return values[next++];
  return 0;
}}
#define reach_error() _Exit(77)
"""
        for suffix in ("int", "uint", "ulong", "long", "uchar"):
            prefix += f"#define __VERIFIER_nondet_{suffix}() nondet(__LINE__)\n"
        body = "\n".join("" if line.startswith(("extern ", "void reach_error")) else line
                         for line in source.read_text().splitlines())
        cfile, native = root / (name + ".c"), root / name
        cfile.write_text(prefix + '#line 1 "fixture.c"\n' + body + "\n")
        built = run([clang, "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                     str(cfile), "-o", str(native)])
        assert built.returncode == 0, built.stderr
        replay = run([str(native)], env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})
        assert replay.returncode == 77, (name, replay.stdout, replay.stderr, witness.read_text())
        print(f"{name}: {len(waypoints)} waypoints, {witness.stat().st_size} bytes; strict replay reached target")

    for name, expected in [("summary_f11_dead_block", 0), ("summary_f11_dead_block_false", 77),
                           ("summary_frame_multifield", 0)]:
        source = (fixtures / (name + ".c")).read_text()
        source = source.replace("extern void __VERIFIER_assert(int);",
                                "#include <assert.h>\n#define __VERIFIER_assert(x) assert(x)")
        source = "\n".join("" if line.startswith("extern ") else line for line in source.splitlines())
        cfile, native = root / (name + ".c"), root / name
        cfile.write_text("#include <stdlib.h>\n#define reach_error() _Exit(77)\n" + source + "\n")
        built = run([clang, "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                     str(cfile), "-o", str(native)])
        assert built.returncode == 0, built.stderr
        replay = run([str(native)], env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})
        assert replay.returncode == expected, (name, replay.stderr)
        print(f"{name}: sanitized native exit {expected}")

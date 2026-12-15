"""Bound summary witness cost and replay its waypoints in sanitized C executions."""
import json
import os
from pathlib import Path
import re
import resource
import signal
import subprocess
import sys
import tempfile

import yaml

frontend, binary, clang = (str(Path(p).resolve()) for p in sys.argv[1:])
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


samples = {
    "witness_summary_large_false": None,
    "witness_summary_false": [11, 22, 33, 44],
    "witness_summary_conditional_false": [11, 22, 33],
    "witness_summary_macro_false": [1, 2, 3, 4, 5, 6],
    "witness_summary_inside_false": [0, 0, 77, 0],
    "witness_summary_reused_site_false": [11, 22, 33, 44, 88],
    "witness_int64_min": [-9223372036854775808, 5],
}
with tempfile.TemporaryDirectory(dir=scratch) as directory:
    root = Path(directory)
    for name, choices in samples.items():
        source = fixtures / (name + ".c")
        witness = root / (name + ".yml")
        result = run([sys.executable, frontend, "--bin", binary, "--clang", clang,
                      str(source.resolve()), "--unwind", "1", "--property", "unreach-call",
                      "--witness", str(witness)], cwd=root, preexec_fn=limit_verifier,
                     env={**os.environ, "TMPDIR": str(root)})
        assert result.returncode == 1, result.stdout + result.stderr
        assert "Summarised 1 array loop" in result.stdout, result.stdout
        # Reject an expanded witness before asking YAML to allocate its AST.
        assert witness.stat().st_size < 12000, witness.stat().st_size
        data = yaml.safe_load(witness.read_text())
        waypoints = [s["segment"][0]["waypoint"] for e in data
                     if e["entry_type"] == "violation_sequence" for s in e["content"]]
        assert waypoints[-1]["type"] == "target", waypoints
        assert len(waypoints) <= 16, waypoints
        returns = [w for w in waypoints if w["type"] == "function_return"]
        assert returns or name == "witness_summary_conditional_false", waypoints
        if choices is None:
            # The omitted middle is a legal nondeterministic completion. Its
            # selected array element must still lead to the target.
            values = [int(re.search(r"== (\d+)", w["constraint"]["value"])[1])
                      for w in returns]
            assert len(values) == 1, values
            choice = f"call == 0 ? {values[0]}u : 77u"
        else:
            choice = "values[call]"
        cases = []
        for i, w in enumerate(waypoints):
            kind = {"function_return": 0, "branching": 1, "target": 2}[w["type"]]
            expression = w.get("constraint", {}).get("value", "1")
            if kind == 0:
                expression = expression.replace("\\result", "value")
            elif kind == 1:
                expression = "value != 0" if expression == "true" else "value == 0"
            cases.append(f"case {i}: if (line == {w['location']['line']} && kind == {kind} "
                         f") {{ if (!({expression})) exit(11); ++waypoint; }} break;")
        prefix = """#include <stdlib.h>
#include <stdio.h>
static unsigned waypoint, call;
static void follow(unsigned line, unsigned kind, unsigned long value) {
  switch (waypoint) {
""" + "\n".join(cases) + """
  }
}
static int branch(unsigned line, int value) { follow(line, 1, value); return value; }
static unsigned long nondet(unsigned line) {
"""
        if choices is not None:
            prefix += "  static const unsigned long values[] = {" + ",".join(str(value) if value >= 0 else str(value + 2**64) + "ULL" for value in choices) + "};\n"
        prefix += f"  unsigned long value = {choice};\n  ++call; follow(line, 0, value); return value;\n}}\n"
        prefix += f"static void error(unsigned line) {{ follow(line, 2, 0); exit(waypoint == {len(waypoints)} ? 0 : 10); }}\n"
        for suffix in ("uint", "ulong", "long", "uchar"):
            prefix += f"#define __VERIFIER_nondet_{suffix}() nondet(__LINE__)\n"
        prefix += "#define reach_error() error(__LINE__)\n"
        lines = source.read_text().splitlines()
        for i, line in enumerate(lines):
            if line.startswith("extern "):
                lines[i] = ""
                continue
            line = re.sub(r"for \(([^;]*);([^;]*);([^)]*)\)",
                          lambda m: f"for ({m[1]};branch(__LINE__, ({m[2]}));{m[3]})", line)
            line = re.sub(r"if \((.*)\)", r"if (branch(__LINE__, (\1)))", line)
            lines[i] = line.replace("return 0;", "return 20;")
        # Preserve source line numbers used by the witness, including macros.
        code = prefix + '#line 1 "fixture.c"\n' + "\n".join(lines) + "\n"
        cfile, native = root / (name + ".c"), root / name
        cfile.write_text(code)
        built = run([clang, "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                     str(cfile), "-o", str(native)])
        assert built.returncode == 0, built.stderr
        replay = run([str(native)], env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})
        assert replay.returncode == 0, (name, replay.stdout, replay.stderr, witness.read_text())
        print(f"{name}: {len(waypoints)} waypoints, {witness.stat().st_size} bytes; native replay reached target")

    # Also execute the original large C fixture, without waypoint hooks. A
    # native failure exit distinguishes reach_error from ordinary return.
    source = (fixtures / "witness_summary_large_false.c").read_text()
    cfile, native = root / "large-original.c", root / "large-original"
    cfile.write_text("#include <stdlib.h>\n" + source + """
static unsigned calls;
unsigned __VERIFIER_nondet_uint(void) { return calls++ == 500000 ? 77 : 0; }
void reach_error(void) { _Exit(77); }
""")
    built = run([clang, "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                 str(cfile), "-o", str(native)])
    assert built.returncode == 0, built.stderr
    replay = run([str(native)], env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})
    assert replay.returncode == 77, replay.stderr

    source = (fixtures / "witness_summary_reused_site_false.c").read_text()
    cfile, native = root / "reuse-original.c", root / "reuse-original"
    cfile.write_text("#include <stdlib.h>\n" + source + """
static unsigned calls;
unsigned __VERIFIER_nondet_uint(void) {
  const unsigned values[] = {11, 22, 33, 44, 88};
  return calls < 5 ? values[calls++] : 0;
}
void reach_error(void) { _Exit(77); }
""")
    built = run([clang, "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                 str(cfile), "-o", str(native)])
    assert built.returncode == 0, built.stderr
    replay = run([str(native)], env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})
    assert replay.returncode == 77, replay.stderr

    # Native check of the new multi-field initializer fixture as well.
    source = (fixtures / "summary_frame_multifield.c").read_text()
    source = source.replace("extern void __VERIFIER_assert(int);",
                            "#include <assert.h>\n#define __VERIFIER_assert(x) assert(x)")
    cfile = root / "multifield.c"
    cfile.write_text(source)
    native = root / "multifield"
    built = run([clang, "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                 str(cfile), "-o", str(native)])
    assert built.returncode == 0, built.stderr
    replay = run([str(native)], env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})
    assert replay.returncode == 0, replay.stderr

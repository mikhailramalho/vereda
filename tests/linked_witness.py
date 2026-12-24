#!/usr/bin/env python3
"""Check linked declaration names by executing their predicates in the source TU."""
import json
import os
from pathlib import Path
import re
import resource
import subprocess
import sys
import tempfile

frontend, binary, clang = (str(Path(arg).resolve()) for arg in sys.argv[1:])
native_clang = os.environ.get("NATIVE_CLANG", clang)
fixtures = Path(__file__).parent / "vereda"
scratch = Path(binary).parent / "scratch"
scratch.mkdir(exist_ok=True)


def native_run(native, width):
    command = [str(native)]
    result = subprocess.run(command, capture_output=True, text=True, timeout=15,
                            env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})
    return result


def compile_native(sources, shim, native, width):
    result = subprocess.run([
        native_clang, f"-m{width}", "-fsanitize=address,undefined",
        "-fno-sanitize-recover=all", "-g", *map(str, sources), str(shim),
        "-o", str(native)], capture_output=True, text=True, timeout=30)
    if width == 32 and result.returncode and re.search(
            r"(?:cannot find|no such file or directory).*?(?:libclang_rt|libasan|libubsan)",
            result.stderr, re.IGNORECASE):
        print("m32: sanitizer runtime unavailable; skipping native sanitizer run")
        return False
    assert result.returncode == 0, result.stdout + result.stderr
    return True


def limit_verifier():
    resource.setrlimit(resource.RLIMIT_AS, (8 * 1024**3, 8 * 1024**3))


with tempfile.TemporaryDirectory(dir=scratch) as directory:
    root = Path(directory)
    # Observe actual declaration dumps without changing the compiler's arguments.
    observed = root / "clang"
    dumps = root / "dumps"
    observed.write_text(f"""#!/usr/bin/env python3
import os
import sys
if "-ast-dump=json" in sys.argv:
    with open({str(dumps)!r}, "a") as log:
        print("dump", file=log)
os.execv({clang!r}, [{clang!r}, *sys.argv[1:]])
""")
    observed.chmod(0o755)
    (root / "llvm-link").symlink_to(Path(clang).with_name("llvm-link"))
    shim = root / "native.c"
    shim.write_text("""
#include <stdlib.h>
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned calls;
  return ++calls % 5 != 0;
}
void reach_error(void) { exit(1); }
""")
    for width in (32, 64):
        for failed in (False, True):
            fixture = fixtures / ("witness_linked_false" if failed else "witness_linked_safe")
            sources = [fixture / name for name in ("main.c", "worker.c", "other.c")]
            witness = root / "witness.yml"
            dumps.write_text("")
            result = subprocess.run([
                sys.executable, str(Path(frontend).with_name("vereda-wrapper.py")), "--bin", binary, "--clang", str(observed),
                f"-m{width}", *map(str, sources), "--k-induction", "--max-k-step", "4",
                "--no-scalar-reachability",
                "--property-file", str(fixtures / "properties/unreach-call.prp"),
                "--witness", str(witness)],
                capture_output=True, text=True, timeout=45, cwd=root,
                preexec_fn=limit_verifier)
            assert result.returncode == int(failed), result.stdout + result.stderr
            assert len(dumps.read_text().splitlines()) == (0 if failed else len(sources))
            text = witness.read_text()
            if failed:
                assert "loop_invariant" not in text, text
            else:
                assert '(s == 0ULL)' in text and '(s == 7ULL)' in text, text
                assert text.count('function: "count"') == 2, text
            native = root / "native"
            native_available = compile_native(sources, shim, native, width)
            if native_available:
                result = native_run(native, width)
                assert result.returncode == int(failed), result.stdout + result.stderr
                assert not result.stderr, result.stderr
            if failed:
                continue
            # Equal source basenames must not overwrite one another's bitcode
            # or attach the last TU's evidence to both functions.
            nested = root / "nested"
            nested.mkdir(exist_ok=True)
            same_name = nested / "worker.c"
            same_name.write_text(sources[2].read_text())
            duplicate = subprocess.run([
                sys.executable, str(Path(frontend).with_name("vereda-wrapper.py")), "--bin", binary, "--clang", clang,
                f"-m{width}", str(sources[0]), str(sources[1]), str(same_name),
                "--k-induction", "--max-k-step", "4",
                "--no-scalar-reachability",
                "--property-file", str(fixtures / "properties/unreach-call.prp"),
                "--witness", str(root / "duplicate.yml")], capture_output=True, text=True,
                timeout=45, cwd=root, preexec_fn=limit_verifier)
            assert duplicate.returncode == 0, duplicate.stdout + duplicate.stderr
            duplicate_text = (root / "duplicate.yml").read_text()
            assert '(s == 0ULL)' in duplicate_text and '(s == 7ULL)' in duplicate_text
            # Compile each emitted predicate at its actual annotation point.
            # A name that resolves to the other TU's static s will fail here.
            rewritten = {source.name: source.read_text().splitlines() for source in sources}
            entries = re.findall(
                r'file_name: ("[^\n]*")\n\s+line: (\d+)\n.*?value: ("[^\n]*")',
                text, re.DOTALL)
            assert len(entries) == 2, text
            for filename, line, predicate in entries:
                name = Path(json.loads(filename)).name
                index = int(line) - 1
                lines = rewritten[name]
                assert "while (" in lines[index], lines[index]
                loop = re.fullmatch(r"\s*while \((.*)\) \{", lines[index])
                assert loop, lines[index]
                lines[index] = ("for (;;) {\nif (!(" + json.loads(predicate) +
                                ")) reach_error();\nif (!(" + loop[1] + ")) break;")
            copies = []
            for name, lines in rewritten.items():
                copy = root / name
                copy.write_text("\n".join(lines) + "\n")
                copies.append(str(copy))
            if native_available:
                compile_native(copies, shim, native, width)
                result = native_run(native, width)
                assert result.returncode == 0 and not result.stderr, result.stdout + result.stderr

    # Change one header after compilation. Its predicate must disappear while
    # the proof and the other unit's independent evidence survive.
    fixture = fixtures / "witness_linked_safe"
    header = root / "symbol.h"
    header.write_text("extern unsigned s;\n")
    worker = root / "changed.c"
    worker.write_text((fixture / "worker.c").read_text().replace(
        "extern unsigned s;", '#include "symbol.h"'))
    proxy = root / "proxy"
    proxy.write_text(f"""#!/usr/bin/env python3
import os
import sys
if "--no-banner" in sys.argv:
    with open({str(header)!r}, "a") as symbols:
        print("#define CHANGED 1", file=symbols)
os.execv({binary!r}, [{binary!r}, *sys.argv[1:]])
""")
    proxy.chmod(0o755)
    changed = subprocess.run([
        sys.executable, frontend, "--bin", str(proxy), "--clang", clang, "-m64",
        str(fixture / "main.c"), str(worker), str(fixture / "other.c"),
        "--k-induction", "--max-k-step", "4", "--no-scalar-reachability",
        "--property", "unreach-call", "--witness", "-"],
        capture_output=True, text=True, timeout=45, cwd=root, preexec_fn=limit_verifier)
    assert changed.returncode == 0, changed.stdout + changed.stderr
    assert "(s == 0ULL)" not in changed.stdout and "(s == 7ULL)" in changed.stdout, changed.stdout

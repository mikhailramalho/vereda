#!/usr/bin/env python3
"""Correctness witnesses under every SV-COMP property, with no-artifact controls."""
from pathlib import Path
import subprocess
import hashlib
import sys
import tempfile

frontend, binary, clang = map(lambda value: str(Path(value).resolve()), sys.argv[1:])
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from vereda_properties import profile_flags  # pylint: disable=wrong-import-position
UNREACH_CALL = str(Path(__file__).resolve().parent / "vereda/properties/unreach-call.prp")
property_file = Path(__file__).parent / "vereda/properties/no-overflow.prp"
no_overflow = "CHECK( init(main()), LTL(G ! overflow) )"

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    sources = {
        "safe": "if (x < 0 || x > 100) return 0; return x + 1;",
        "custom": "if (x < 0 || x > 100) return 0; return x + 1;",
        "overflow": "return x + 1;",
        "unknown": "int i = 0; while (__VERIFIER_nondet_int()) ++i; return i;",
    }
    for name, body in sources.items():
        entry = "start" if name == "custom" else "main"
        (root / (name + ".c")).write_text(
            "extern int __VERIFIER_nondet_int(void);\n"
            f"int {entry}(void) {{ int x = __VERIFIER_nondet_int(); " + body + " }\n")
    custom_property = root / "custom.prp"
    custom_property.write_text("CHECK( init(start()), LTL(G ! overflow) )\n")
    sequence = 0

    def run(name, width, extra=(), expected=0, property_flags=None):
        global sequence
        sequence += 1
        cwd = root / str(sequence)
        cwd.mkdir()
        flags = (["--property-file", str(property_file.resolve())]
                 if property_flags is None else property_flags)
        bound = [] if "--unwind" in extra else ["--max-k-step", "1"]
        result = subprocess.run(
            [sys.executable, (str(Path(frontend).with_name("vereda-wrapper.py")) if "--property-file" in flags else frontend), "--bin", binary, "--clang", clang,
             f"-m{width}", *bound, *flags, *extra,
             str(root / (name + ".c"))], cwd=cwd, capture_output=True,
            text=True, timeout=30)
        assert result.returncode == expected, result.stdout + result.stderr
        return result, cwd / "witness.yml"

    for width in (32, 64):
        result, witness = run("safe", width)
        assert witness.exists(), result.stdout + result.stderr
        text = witness.read_text()
        assert 'format_version: "2.0"' in text, text
        assert 'entry_type: "invariant_set"' in text, text
        assert no_overflow in text and "call(reach_error())" not in text, text
        assert "content: []" in text, text
        model = "ILP32" if width == 32 else "LP64"
        assert f'data_model: "{model}"' in text, text
        assert hashlib.sha256((root / "safe.c").read_bytes()).hexdigest() in text
        result, witness = run("custom", width, property_flags=[
            "--property-file", str(custom_property)])
        assert "CHECK( init(start()), LTL(G ! overflow) )" in witness.read_text()
        result, witness = run("safe", width, ["--witness", "-"])
        assert no_overflow in result.stdout and "content: []" in result.stdout
        assert not witness.exists()
        result, witness = run("overflow", width, expected=1)
        assert "FALSE_OVERFLOW" in result.stdout and not witness.exists()
        assert "a violation witness needs a call to reach_error as its target" in result.stderr
        result, witness = run("unknown", width, expected=2)
        assert "VERIFICATION UNKNOWN" in result.stdout and not witness.exists()
        result, witness = run("safe", width, ["--no-unwinding-assertions"])
        assert not witness.exists()
        result, witness = run("unknown", width, ["--unwind", "1"], expected=1)
        assert "unwinding assertion" in result.stdout and "UNKNOWN" in result.stdout
        assert not witness.exists()
        result, witness = run("safe", width, ["--witness", "witness.yml"],
                              property_flags=profile_flags("unreach-call", UNREACH_CALL))
        assert "G ! call(reach_error())" in witness.read_text()
        assert no_overflow not in witness.read_text()

    # Every other SV-COMP property gets an empty correctness witness with its
    # property file's text, valid-memsafety's three CHECK lines included.
    (root / "plain.c").write_text("int main(void) { int a[2] = {0, 1}; return a[1]; }\n")
    specifications = {
        "termination": "CHECK( init(main()), LTL(F end) )",
        "valid-memcleanup": "CHECK( init(main()), LTL(G valid-memcleanup) )",
        "valid-memsafety": "CHECK( init(main()), LTL(G valid-free) )\\n"
                           "CHECK( init(main()), LTL(G valid-deref) )\\n"
                           "CHECK( init(main()), LTL(G valid-memtrack) )",
    }
    for prp, specification in specifications.items():
        result, witness = run("plain", 64, property_flags=[
            "--property-file", str(property_file.with_name(prp + ".prp"))])
        text = witness.read_text()
        assert f'specification: "{specification}"' in text, text
        assert "content: []" in text, text

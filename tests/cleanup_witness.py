"""Check cleanup targets against the C statements that end execution."""
from pathlib import Path
import subprocess
import sys
import tempfile

import yaml

frontend, binary, clang = sys.argv[1:]
wrapper = str(Path(frontend).with_name("vereda-wrapper.py"))
prp = Path(__file__).resolve().parent / "vereda/properties/valid-memcleanup.prp"
with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    source = root / "cleanup.c"
    witness = root / "witness.yml"
    for body, target in (
        ("return 0;", "return"),
        ("", "}"),
        ("exit(1);", "exit"),
        ("abort();", "abort"),
        ("if (n) { free(p); return 1; }\n  return 0;", "return 0"),
        ("if (n) return 1;\n  free(p);\n  return 0;", "return 1"),
        ("free(p); return 0;", None),
    ):
        source.write_text(f"""#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {{
  unsigned n = __VERIFIER_nondet_uint();
  void *p = malloc(4);
  {body}
}}
""")
        witness.unlink(missing_ok=True)
        proc = subprocess.run([sys.executable, wrapper, "--bin", binary, "--clang", clang,
                               "--property-file", str(prp), str(source)], cwd=root,
                              text=True, capture_output=True, check=False)
        assert proc.returncode == (1 if target else 0), proc
        entry, = yaml.safe_load(witness.read_text())
        metadata = entry["metadata"]
        assert metadata["task"]["specification"] == prp.read_text().strip()
        if not target:
            assert entry["entry_type"] == "invariant_set"
            continue
        assert "FALSE_MEMCLEANUP" in proc.stdout
        assert entry["entry_type"] == "violation_sequence"
        assert metadata["format_version"] == "2.3"
        steps = [item["waypoint"] for segment in entry["content"] for item in segment["segment"]]
        assert [s["type"] for s in steps].count("target") == 1
        assert steps[-1]["type"] == "target"
        loc = steps[-1]["location"]
        assert loc["file_name"] == str(source) and loc["function"] == "main"
        line = source.read_text().splitlines()[loc["line"] - 1]
        assert line[loc["column"] - 1:].startswith(target), (body, loc)
        if "if (n)" in body:
            call, = [s for s in steps if s["type"] == "function_return"]
            assert call["location"]["line"] == 4
            value = int(call["constraint"]["value"].split(" == ")[1])
            assert bool(value) == (target == "return 1")

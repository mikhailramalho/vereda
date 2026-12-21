"""Check that a race is one unordered pair of targets, including repeated sites."""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

import yaml

frontend, binary, clang = sys.argv[1:]
prp = Path(__file__).resolve().parent / "vereda/properties/no-data-race.prp"
with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    for repeated in (False, True):
        source = root / "race.c"
        second = "pthread_create(&b, 0, worker, 0);" if repeated else "shared = 2;"
        source.write_text(f"""#include <pthread.h>
int shared;
void *worker(void *p) {{
  shared = 1;
  return 0;
}}
int main(void) {{
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  {second}
  return 0;
}}
""")
        witness = root / ("explicit.yml" if repeated else "witness.yml")
        options = ["--witness", str(witness)] if repeated else []
        proc = subprocess.run([sys.executable, str(Path(frontend).with_name("vereda-wrapper.py")), "--bin", binary, "--clang", clang,
                               "--property-file", str(prp), *options, str(source)],
                              cwd=root, text=True, capture_output=True, check=False)
        assert proc.returncode == 1 and "FALSE_DATARACE" in proc.stdout, proc
        entry, = yaml.safe_load(witness.read_text())
        assert entry["entry_type"] == "violation_sequence"
        metadata = entry["metadata"]
        assert metadata["format_version"] == "2.4"
        assert metadata["task"]["specification"] == prp.read_text().strip()
        assert metadata["task"]["input_file_hashes"] == {
            str(source): hashlib.sha256(source.read_bytes()).hexdigest()}
        final, = entry["content"]
        sites = []
        for item in final["segment"]:
            point = item["waypoint"]
            assert (point["type"], point["action"], point["thread_id"]) == ("target", "follow", "any")
            loc = point["location"]
            assert loc["file_name"] == str(source)
            assert loc["column"] == 3, loc
            sites.append((loc["line"], loc["function"]))
        assert sorted(sites) == [(4, "worker"), (4, "worker") if repeated else (10, "main")], sites

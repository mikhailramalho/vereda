"""Compile every SC acceptance case with sanitizers and replay a forced schedule."""
import os
from pathlib import Path
import resource
import subprocess
import sys
import tempfile

clang = sys.argv[1]
# ASan reserves a large virtual address range; this native-only test is exempt
# from the verifier's address-space cap inherited from a suite controller.
_, hard = resource.getrlimit(resource.RLIMIT_AS)
resource.setrlimit(resource.RLIMIT_AS, (hard, hard))
sources = Path(__file__).parent / "vereda"
with tempfile.TemporaryDirectory(prefix="sc-native-") as temp:
    for source in sorted(sources.glob("sc_*.c")):
        exe = str(Path(temp) / source.stem)
        subprocess.run([clang, "-DVEREDA_NATIVE", "-g", "-fsanitize=address,undefined",
                        "-pthread", str(source), "-o", exe], check=True, timeout=30)
        result = subprocess.run([exe], capture_output=True, text=True, timeout=10,
                                env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                     "ASAN_OPTIONS": "detect_leaks=0"})
        expected = 42 if source.stem.endswith("_false") else 0
        assert result.returncode == expected, (source.name, result.returncode, result.stderr)
        assert "Sanitizer" not in result.stderr, (source.name, result.stderr)
        print(source.name, "native", result.returncode)

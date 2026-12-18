#!/usr/bin/env python3
"""Unit and end-to-end tests for tests/metamorphic.py."""
from pathlib import Path
import os
import stat
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import metamorphic  # noqa: E402

binary, clang = sys.argv[1:]
llvm_as = str(Path(clang).resolve().parent / "llvm-as")


def verify_ir(ir_text, label):
    proc = subprocess.run([llvm_as, "-o", os.devnull], input=ir_text,
                          text=True, capture_output=True, check=False, timeout=30)
    assert proc.returncode == 0, f"{label} produced invalid IR:\n{proc.stderr}\n{ir_text}"


# 1. Unit tests for IR transforms.
sample_ll = """\
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

@0 = private unnamed_addr constant [3 x i8] c"hi\\00", align 1
@1 = private unnamed_addr constant [4 x i8] c"bye\\00", align 1
@g_a = internal global i32 1, align 4
@g_b = global i32 2, align 4

define internal i32 @helper(i32 %x) {
entry:
  %a = load i32, ptr @g_a, align 4
  %s = add i32 %x, %a
  ret i32 %s
}

define i32 @main() {
entry:
  %b = load i32, ptr @g_b, align 4
  %r = call i32 @helper(i32 %b)
  %p0 = getelementptr inbounds [3 x i8], ptr @0, i64 0, i64 0
  %p1 = getelementptr inbounds [4 x i8], ptr @1, i64 0, i64 0
  %c0 = load i8, ptr %p0, align 1
  %c1 = load i8, ptr %p1, align 1
  %e = add i8 %c0, %c1
  %z = zext i8 %e to i32
  %tot = add i32 %r, %z
  ret i32 %tot
}
"""
dummy_cfg = {"uses_threads_flag": False, "preserved_run_names": {"main"}}
# Also verify line +N and YAML line: N filters for split expectations.
assert metamorphic._expect_mentions_source_loc("EXPECT: FAILED line +21 ", "foo.c")
assert metamorphic._expect_mentions_source_loc("EXPECT: line: 15", "foo.c")
assert not metamorphic._expect_mentions_source_loc("EXPECT: ^VERIFICATION FAILED$", "foo.c")

# dead-used: adds internal helper + @llvm.compiler.used + strlen decl.
dead_ir, skip = metamorphic.transform_dead_used(sample_ll, dummy_cfg)
assert skip is None and dead_ir is not None
assert "@llvm.compiler.used" in dead_ir
assert "@meta_dead_fn" in dead_ir
assert "@strlen" in dead_ir
verify_ir(dead_ir, "dead-used")

# dead-used with existing @llvm.compiler.used and 32-bit strlen.
sample_32 = sample_ll.replace("p272:64:64", "p:32:32").replace("x86_64", "i386") + (
    '\n@llvm.compiler.used = appending global [1 x ptr] [ptr @g_a], section "llvm.metadata"\n'
)
dead_32, skip = metamorphic.transform_dead_used(sample_32, dummy_cfg)
assert skip is None and "[2 x ptr]" in dead_32 and "declare i32 @strlen(ptr)" in dead_32
verify_ir(dead_32, "dead-used-32")

# dead-used skips threaded IR.
thread_ll = sample_ll + "\ndeclare i32 @pthread_create(ptr, ptr, ptr, ptr)\n"
_, skip = metamorphic.transform_dead_used(thread_ll, dummy_cfg)
assert skip == "uses threads", skip

# reorder: reverses globals and functions, keeps unnamed numeric globals valid.
reordered, skip = metamorphic.transform_reorder(sample_ll)
assert skip is None and reordered is not None
assert reordered.index("@g_b") < reordered.index("@g_a")
assert reordered.index("define i32 @main") < reordered.index("define internal i32 @helper")
verify_ir(reordered, "reorder")

# rename: renames helper, g_a, g_b; preserves main, reach_error, __VERIFIER_*.
renamed, rmap = metamorphic.transform_rename(sample_ll, dummy_cfg)
assert isinstance(rmap, dict) and "helper" in rmap and "g_a" in rmap and "g_b" in rmap
assert "main" not in rmap
assert "@helper" not in renamed and "@g_a" not in renamed and "@g_b" not in renamed
verify_ir(renamed, "rename")

# rename skips inline asm modules.
asm_ll = sample_ll + '\ndefine void @f() { call void asm "nop", ""()\n ret void }\n'
out_asm, reason = metamorphic.transform_rename(asm_ll, dummy_cfg)
assert out_asm is None and reason == "contains inline asm", reason

# 2. End-to-end tests via subprocess against the real verifier binary.
with tempfile.TemporaryDirectory(prefix="vereda-meta-test-") as directory:
    tmp = Path(directory)
    suite = tmp / "sample"
    suite.mkdir()

    # Single-file test with static macro-initialized global + helper + main.
    (suite / "ok_split.c").write_text(
        "// RUN: --unwind 3\n"
        "// EXPECT: ^VERIFICATION SUCCESSFUL$\n"
        "#include <assert.h>\n"
        "#include <stdint.h>\n"
        "static uint32_t acc = UINT32_MAX;\n"
        "static uint32_t bump(uint32_t d) { acc += d; return acc; }\n"
        "int main(void) {\n"
        "  assert(bump(1) == 0);\n"
        "  assert(bump(5) == 5);\n"
        "  return 0;\n"
        "}\n"
    )
    # Failing baseline test must be skipped, not counted against variants.
    (suite / "bad_baseline.c").write_text(
        "// RUN: --unwind 2\n"
        "// EXPECT: ^VERIFICATION SUCCESSFUL$\n"
        "#include <assert.h>\n"
        "int helper(int x) { return x + 1; }\n"
        "int main(void) { assert(helper(1) == 99); return 0; }\n"
    )

    report = tmp / "report.json"
    cmd = [
        sys.executable, str(HERE / "metamorphic.py"),
        "--bin", binary, "--clang", clang,
        "-j", "2", "-v", "--json", str(report),
        str(suite),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True, check=False, timeout=60)
    assert res.returncode == 0, res.stdout + res.stderr
    assert res.stdout.strip() == "", res.stdout

    # Test -R filtering and repeatable --transform.
    res_filt = subprocess.run(
        [sys.executable, str(HERE / "metamorphic.py"),
         "--bin", binary, "--clang", clang,
         "--transform", "dead-used", "--transform", "reorder",
         "-R", "ok_split$", str(suite)],
        capture_output=True, text=True, check=False, timeout=60,
    )
    assert res_filt.returncode == 0, res_filt.stdout + res_filt.stderr

    # Test nonzero exit and one-line diff reporting using a mock binary that
    # flips verdict when @meta_dead_fn is present in the IR.
    mock_bin = tmp / "mock_vereda.py"
    mock_bin.write_text(
        "#!/usr/bin/env python3\n"
        "import sys\n"
        "ir = open(sys.argv[-1], encoding='utf-8').read()\n"
        "if 'meta_dead_fn' in ir:\n"
        "    print('VERIFICATION FAILED')\n"
        "    sys.exit(1)\n"
        "print('VERIFICATION SUCCESSFUL')\n"
        "sys.exit(0)\n"
    )
    mock_bin.chmod(mock_bin.stat().st_mode | stat.S_IXUSR)
    res_diff = subprocess.run(
        [sys.executable, str(HERE / "metamorphic.py"),
         "--bin", str(mock_bin), "--clang", clang,
         "--transform", "dead-used", "-R", "ok_split$", str(suite)],
        capture_output=True, text=True, check=False, timeout=60,
    )
    assert res_diff.returncode != 0, res_diff.stdout + res_diff.stderr
    lines = [l for l in res_diff.stdout.splitlines() if l.strip()]
    assert len(lines) == 1 and "dead-used" in lines[0] and "ok_split" in lines[0], lines

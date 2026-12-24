"""Compile every SC acceptance case with sanitizers and replay a forced schedule."""
import argparse
import os
from pathlib import Path
import resource
import re
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("clang")
parser.add_argument("benchmarks", nargs="*")
parser.add_argument("--group", nargs=2, type=int, default=(1, 1), metavar=("INDEX", "COUNT"))
args = parser.parse_args()
clang = args.clang
group, count = args.group
if not 1 <= group <= count:
    parser.error("expected 1 <= INDEX <= COUNT")


def assigned(index):
    return index % count == group - 1


# ASan reserves a large virtual address range; this native-only test is exempt
# from the verifier's address-space cap inherited from a suite controller.
_, hard = resource.getrlimit(resource.RLIMIT_AS)
resource.setrlimit(resource.RLIMIT_AS, (hard, hard))
sources = Path(__file__).parent / "vereda"
with tempfile.TemporaryDirectory(prefix="sc-native-") as temp:
    # Blocking cases each consume the full execution timeout. Distribute them
    # independently of the other cases while preserving standalone order.
    positions = {False: 0, True: 0}
    for source in sorted([*sources.glob("sc_*.c"), *sources.glob("single_mutex_*.c"),
                          *sources.glob("single_barrier_*.c")]):
        native = source.read_text()
        blocks = "// NATIVE: BLOCK" in native
        positions[blocks] += 1
        if not assigned(positions[blocks] - 1):
            continue
        exe = str(Path(temp) / source.stem)
        subprocess.run([clang, "-DVEREDA_NATIVE", "-g", "-fsanitize=address,undefined",
                        "-pthread", str(source), "-o", exe], check=True, timeout=30)
        # Unsupported lifecycle tests can deliberately exercise POSIX undefined
        # behavior. They have no portable native execution verdict.
        if "// NATIVE: UNDEFINED" in native:
            print(source.name, "native compile only: undefined behavior")
            continue
        try:
            result = subprocess.run([exe], stdin=subprocess.DEVNULL, capture_output=True,
                                    text=True, timeout=10, cwd=temp,
                                    env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                         "ASAN_OPTIONS": "detect_leaks=0"})
        except subprocess.TimeoutExpired:
            assert blocks, (source.name, "unexpected native timeout")
            print(source.name, "native blocked")
            continue
        assert not blocks, (source.name, "expected native blocking", result.returncode, result.stderr)
        expected = 42 if source.stem.endswith("_false") else 0
        assert result.returncode == expected, (source.name, result.returncode, result.stderr)
        assert "Sanitizer" not in result.stderr, (source.name, result.stderr)
        print(source.name, "native", result.returncode)

    if assigned(0):
        # The imported atomic-char increment is a load followed by a store. Force
        # both reads before either store, retaining its original callback body.
        source = sources.parent / "esbmc-unix" / "github_9441_atomic_narrow_rmw_fail.c"
        ir = Path(temp) / "narrow.ll"
        subprocess.run([clang, "-S", "-emit-llvm", "-O0", "-g", "-fsanitize=address,undefined",
                        "-pthread", str(source), "-o", str(ir)], check=True, timeout=30)
        lines = ir.read_text().splitlines()
        inside = False
        inserted = 0
        rewritten = []
        declared = False
        for line in lines:
            if line.startswith("define ") and not declared:
                rewritten.append("declare void @native_after_read()")
                declared = True
            if re.match(r"define .*@t\(", line):
                inside = True
            rewritten.append(line)
            if inside and re.search(r"load atomic i8, ptr @c seq_cst", line):
                rewritten.append("  call void @native_after_read()")
                inserted += 1
            if line == "}":
                inside = False
        assert inserted == 1, "expected exactly one atomic-char read in the imported worker"
        ir.write_text("\n".join(rewritten) + "\n")
        hooks = Path(temp) / "narrow_hooks.c"
        hooks.write_text(r"""
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
extern _Atomic char c;
static pthread_barrier_t reads;
__attribute__((constructor)) static void prepare(void) {
  if (pthread_barrier_init(&reads, 0, 2)) _Exit(44);
}
void native_after_read(void) { pthread_barrier_wait(&reads); }
__attribute__((noreturn)) void __assert_fail(const char *expr, const char *file,
                                           unsigned line, const char *function) {
  _Exit(atomic_load(&c) == 1 ? 42 : 43);
}
""")
        exe = str(Path(temp) / "narrow")
        subprocess.run([clang, "-g", "-fsanitize=address,undefined", "-pthread", str(ir),
                        str(hooks), "-o", exe], check=True, timeout=30)
        result = subprocess.run([exe], stdin=subprocess.DEVNULL, capture_output=True,
                                text=True, timeout=10, cwd=temp,
                                env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                     "ASAN_OPTIONS": "detect_leaks=0"})
        assert result.returncode == 42, (source.name, result.returncode, result.stderr)
        assert "Sanitizer" not in result.stderr, (source.name, result.stderr)
        print(source.name, "native forced lost update", result.returncode)

    # Lifecycle support also admits these imported unjoined-thread examples.
    # Serial workers suffice for the stable-state pair and its unconditional
    # failure. The two shared-read failures need synchronization at their LLVM
    # access sites, preserving the original program operations and assertions.
    lifecycle = ("github_8007", "github_8007_safe", "github_8712_shared_counter_fail",
                 "state_hashing_callsite_sound", "state_hashing_callsite_sound_fail")
    for index, name in enumerate(lifecycle, start=1):
        if not assigned(index):
            continue
        source = sources.parent / "esbmc" / (name + ".c")
        forced = name in ("github_8007", "github_8712_shared_counter_fail")
        ir = Path(temp) / (name + ".ll")
        command = [clang, "-S", "-emit-llvm", "-O0", "-g",
                   "-fsanitize=address,undefined", "-pthread"]
        if not forced:
            command += ["-DVEREDA_NATIVE", "-include", "pthread.h", "-include",
                        str(sources.parent / "concurrency_native.h")]
        subprocess.run(command + [str(source), "-o", str(ir)], check=True, timeout=30)
        if forced:
            rewritten = []
            declared = False
            function = ""
            reads = writes = creates = 0
            for line in ir.read_text().splitlines():
                if line.startswith("define "):
                    if not declared:
                        rewritten.append("declare void @native_schedule(i32)")
                        declared = True
                    function = line.split("@", 1)[1].split("(", 1)[0]
                rewritten.append(line)
                if name == "github_8007":
                    if function == "main" and re.search(r"load i32, ptr @g[, ]", line):
                        reads += 1
                        if reads == 1:
                            rewritten.append("  call void @native_schedule(i32 0)")
                    if function == "writer" and re.search(r"store i32 1, ptr @g[, ]", line):
                        writes += 1
                        # The worker waits before the write, then publishes it.
                        rewritten.insert(len(rewritten) - 1,
                                         "  call void @native_schedule(i32 1)")
                        rewritten.append("  call void @native_schedule(i32 2)")
                else:
                    if function == "t" and re.search(r"store i32 .*, ptr @g[, ]", line):
                        writes += 1
                        rewritten.append("  call void @native_schedule(i32 3)")
                    if function == "main" and "call i32 @pthread_create(" in line:
                        creates += 1
                        rewritten.append("  call void @native_schedule(i32 4)")
            if name == "github_8007":
                assert (reads, writes) == (2, 1), (name, reads, writes)
            else:
                assert writes == 2 and creates == 1, (name, writes, creates)
            ir.write_text("\n".join(rewritten) + "\n")
        hooks = Path(temp) / (name + "_hooks.c")
        hooks.write_text(r"""
#include <pthread.h>
#include <stdlib.h>
static pthread_barrier_t first, second;
__attribute__((constructor)) static void prepare(void) {
  if (pthread_barrier_init(&first, 0, 2) ||
      pthread_barrier_init(&second, 0, 2)) _Exit(44);
}
extern int g;
void native_schedule(int site) {
  if (site == 0) {
    pthread_barrier_wait(&first);
    pthread_barrier_wait(&second);
  } else if (site == 1 || site == 4) {
    pthread_barrier_wait(&first);
  } else if (site == 2) {
    pthread_barrier_wait(&second);
  } else if (site == 3 && g == 5) {
    pthread_barrier_wait(&first);
    /* Main observes five while this worker waits until process exit. */
    pthread_barrier_wait(&second);
  }
}
__attribute__((noreturn)) void __assert_fail(const char *expr, const char *file,
                                           unsigned line, const char *function) {
  _Exit(42);
}
""" if forced else r"""
#include <stdlib.h>
__attribute__((noreturn)) void __assert_fail(const char *expr, const char *file,
                                           unsigned line, const char *function) {
  _Exit(42);
}
""")
        exe = str(Path(temp) / name)
        subprocess.run([clang, "-g", "-fsanitize=address,undefined", "-pthread",
                        str(ir), str(hooks), "-o", exe], check=True, timeout=30)
        result = subprocess.run([exe], stdin=subprocess.DEVNULL, capture_output=True,
                                text=True, timeout=10, cwd=temp,
                                env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                     "ASAN_OPTIONS": "detect_leaks=0"})
        expected = 42 if name in ("github_8007", "github_8712_shared_counter_fail",
                                 "state_hashing_callsite_sound_fail") else 0
        assert result.returncode == expected, (name, result.returncode, result.stderr)
        assert "Sanitizer" not in result.stderr, (name, result.stderr)
        print(source.name, "native imported lifecycle", result.returncode)

    # Shared pointer imports all have one writer and a main observation of g.
    # Release the real child after main's store of two and wait for its return
    # before main reads. This forces g == 1 without racing native C accesses.
    shared_imports = (
        'mpor_aggregate_ptr_race',
        'mpor_aggregate_ptr_race_addrof',
        'mpor_aggregate_ptr_race_addrof_local',
        'mpor_aggregate_ptr_race_addrof_locked',
        'mpor_aggregate_ptr_race_addrof_merged',
        'mpor_aggregate_ptr_race_addrof_nested',
        'mpor_aggregate_ptr_race_addrof_offset',
        'mpor_aggregate_ptr_race_addrof_union',
        'mpor_aggregate_ptr_race_anon',
        'mpor_aggregate_ptr_race_array',
        'mpor_aggregate_ptr_race_array_decay',
        'mpor_aggregate_ptr_race_arrow',
        'mpor_aggregate_ptr_race_local',
        'mpor_aggregate_ptr_race_member_index',
        'mpor_aggregate_ptr_race_nested',
        'mpor_aggregate_ptr_race_prefix',
        'mpor_aggregate_ptr_race_symbolic_offset',
        'mpor_aggregate_ptr_race_symbolic_offset_locked',
        'mpor_aggregate_ptr_race_symbolic_skip_mismatch',
        'mpor_aggregate_ptr_race_symbolic_struct_member',
        'mpor_aggregate_ptr_race_symbolic_union',
        'mpor_aggregate_ptr_race_union',
        'mpor_aggregate_ptr_race_union_struct',
        'mpor_nested_deref_race',
    )
    for name in shared_imports[group - 1::count]:
        source = sources.parent / "esbmc-unix" / (name + ".c")
        safe = name.endswith("_locked")
        header = Path(temp) / "shared_hooks.h"
        header.write_text("""
#include <pthread.h>
int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);
int native_create(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
#define pthread_create native_create
""")
        ir = Path(temp) / (name + ".ll")
        command = [clang, "-S", "-emit-llvm", "-O0", "-g", "-fsanitize=address,undefined",
                   "-pthread", "-include", "pthread.h"]
        command += (["-DVEREDA_NATIVE", "-include", str(sources.parent / "concurrency_native.h")]
                    if safe else ["-include", str(header)])
        subprocess.run(command + [str(source), "-o", str(ir)], check=True, timeout=30)
        if not safe:
            rewritten = []
            declared = False
            function = ""
            stores = 0
            for line in ir.read_text().splitlines():
                if line.startswith("define "):
                    if not declared:
                        rewritten.append("declare void @native_after_store()")
                        declared = True
                    function = line.split("@", 1)[1].split("(", 1)[0]
                rewritten.append(line)
                if function == "main" and re.search(r"store i32 2, ptr @g[, ]", line):
                    stores += 1
                    rewritten.append("  call void @native_after_store()")
            assert stores == 1, (name, stores)
            ir.write_text("\n".join(rewritten) + "\n")
        hooks = Path(temp) / (name + "_hooks.c")
        hooks.write_text(r"""
#include <pthread.h>
#include <stdlib.h>
static pthread_barrier_t go, done;
static void *(*callback)(void *);
static void *argument;
__attribute__((constructor)) static void prepare(void) {
  if (pthread_barrier_init(&go, 0, 2) || pthread_barrier_init(&done, 0, 2)) _Exit(44);
}
static void *worker(void *unused) {
  pthread_barrier_wait(&go);
  void *result = callback(argument);
  pthread_barrier_wait(&done);
  return result;
}
int native_create(pthread_t *t, const pthread_attr_t *attr, void *(*fn)(void *), void *arg) {
  callback = fn; argument = arg;
  return pthread_create(t, attr, worker, 0);
}
void native_after_store(void) {
  pthread_barrier_wait(&go);
  pthread_barrier_wait(&done);
}
int __VERIFIER_nondet_int(void) { return 1; }
void __VERIFIER_assume(int b) { if (!b) _Exit(43); }
__attribute__((noreturn)) void __assert_fail(const char *expr, const char *file,
                                           unsigned line, const char *function) {
  _Exit(42);
}
""" if not safe else r"""
#include <stdlib.h>
__attribute__((noreturn)) void __assert_fail(const char *expr, const char *file,
                                           unsigned line, const char *function) { _Exit(42); }
""")
        exe = str(Path(temp) / name)
        subprocess.run([clang, "-g", "-fsanitize=address,undefined", "-pthread",
                        str(ir), str(hooks), "-o", exe], check=True, timeout=30)
        result = subprocess.run([exe], stdin=subprocess.DEVNULL, capture_output=True,
                                text=True, timeout=10, cwd=temp,
                                env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                     "ASAN_OPTIONS": "detect_leaks=0"})
        assert result.returncode == (0 if safe else 42), (name, result.returncode, result.stderr)
        assert "Sanitizer" not in result.stderr, (name, result.stderr)
        print(name, "native shared pointer replay", result.returncode)

    # Optional benchmark sources use their actual POSIX rendezvous to force
    # all participants past the barrier, and choose the violating input.
    # CMake's portable native suite needs no external benchmark checkout.
    for filename in args.benchmarks[group - 1::count]:
        source = Path(filename).resolve()
        hooks = Path(temp) / "posix_benchmark_hooks.c"
        hooks.write_text(r"""
#include <stdlib.h>
int __VERIFIER_nondet_int(void) { return 1; }
__attribute__((noreturn)) void __assert_fail(const char *expr, const char *file,
                                           unsigned line, const char *function) {
  _Exit(42);
}
""")
        exe = str(Path(temp) / "posix_benchmark")
        subprocess.run([clang, "-g", "-fsanitize=address,undefined", "-pthread",
                        str(source), str(hooks), "-o", exe], check=True, timeout=30)
        result = subprocess.run([exe], stdin=subprocess.DEVNULL, capture_output=True,
                                text=True, timeout=10, cwd=temp,
                                env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                     "ASAN_OPTIONS": "detect_leaks=0"})
        assert result.returncode == 42, (source.name, result.returncode, result.stderr)
        assert "Sanitizer" not in result.stderr, (source.name, result.stderr)
        print(source.name, "native forced POSIX rendezvous", result.returncode)

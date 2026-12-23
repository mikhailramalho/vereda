# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Vereda is a bounded model checker (k-induction planned) for C, working on LLVM IR. It is
built next to ESBMC (not as a replacement), so its flags, output and property ids follow
ESBMC's.
`docs/plan.md` has the goals and milestones, `docs/architecture.md` the stage layout and
its rules, `docs/survey/` a dated log of measurements and design decisions, one file each.

## Build, run, test

```sh
cmake -S . -B build -G Ninja -DDOWNLOAD_DEPENDENCIES=ON   # installed LLVM 23, else the pinned one; camada
cmake --build build                                       # the existing build/ may use Makefiles
ctest --test-dir build -L vereda -j8                      # Vereda's own suite (fast; the suite dir is the label)
ctest --test-dir build -j$(nproc)                         # everything, incl. ~6,500 imported esbmc* tests
ctest --test-dir build -R 'vereda/loop_nested$' --output-on-failure   # one test
```

Vereda builds with LLVM 23 only, and takes any rustc built on LLVM 23 (1.100.0 is the pinned one). With `DOWNLOAD_DEPENDENCIES`, a given `LLVM_DIR`, else an
LLVM 23 in `/usr/lib/llvm-23`, else the pinned release (downloaded) is used, its own
clang/lld becoming the compiler and linker (the release is an LTO build). camada is
downloaded unless `camada_DIR` is given, and mimalloc's sources (built in place of glibc's
malloc) unless `MIMALLOC_SOURCE_DIR` is. Set
`VEREDA_DEPS_DIR` to share downloads between build directories and worktrees. Without
`DOWNLOAD_DEPENDENCIES`, set `LLVM_DIR` (LLVM 23) and `camada_DIR`. A build directory
configured with an older LLVM fails to configure; reconfigure it with `cmake --fresh`.

Rust uses `RUSTC_EXECUTABLE` when given, else the rustc on PATH if it is built on LLVM 23, else (with
`DOWNLOAD_DEPENDENCIES`) the pinned compiler and standard library installed under
the dependency directory. CMake saves the selected path beside the binary;
`vereda file.rs` uses it, or `--rustc`/`RUSTC` to override it. Rust compiles at
opt-level 0 with debug info, overflow checks and panic=abort. Ordinary Rust main
is called directly, bypassing runtime startup. The front end links the standard
library bodies a program calls from the sysroot rlibs' embedded bitcode (cached as
`rust-std-<hash>.bc` beside the binary; all crates but `RUST_STD_SKIP` in `vereda`). Source verification currently
supports the 64-bit host only; C sanitizer flags are rejected.

Run the verifier through the front end, which compiles C with clang (and llvm-link for
several files) and forwards every flag it does not know to the binary:

```sh
./vereda --clang build/deps/llvm/LLVM-23.1.6-Linux-X64/bin/clang file.c --unwind 5
./vereda -h                      # front-end flags, then the binary's
```

The binary (`build/vereda-bin`) takes only `.bc`/`.ll`; its flags are `cl::opt`s in
`src/driver/main.cpp`. Useful for debugging: `--dump-ir-only`, `--dump-smt-only`,
`--dump-dir <dir>`, `--keep-ir` (front end). Exit codes: 0 SUCCESSFUL, 1 FAILED, 2 UNKNOWN,
6 error (as ESBMC). Without `--unwind` the binary checks bounds 1, 2, ... (incremental
BMC, up to `--max-k-step`, 384); `--no-incremental-bmc` unrolls each loop until its next
iteration is unreachable instead.

## Regression tests

A test is a `.c`, `.i`, `.rs` or `.ll` file directly under `tests/<suite>/`, or
`tests/<suite>/<name>/main.c` for multi-file tests. Its comment header (`;` in IR)
drives `tests/run.py`:

```c
// RUN: --unwind 5                 flags for vereda
// EXPECT: ^VERIFICATION FAILED$   regex, re.MULTILINE, must match
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// MODE: KNOWNBUG                  CORE (default), THOROUGH, KNOWNBUG, FUTURE
// FILES: helper.c                 extra sources next to the test
// CWD: %S                         directory to run in (%S: the test's), default a fresh one
```

KNOWNBUG and FUTURE tests show as skipped while some expectation fails; when one starts
passing, promote it to CORE. `--mark` records the verdict each one gave as
`// Vereda: verdict X`, and a run that gives another verdict fails (exit 4) saying whether
it got worse, is now right (promote it), or just changed (re-mark it). New test files need a cmake re-configure to be picked up
(the glob uses CONFIGURE_DEPENDS, so `cmake --build` usually handles it).
`tests/import_esbmc.py <esbmc>/regression [suite ...]` imports ESBMC's C tests,
translating flags and dropping expectations only ESBMC's output can match (its VCC
counts, its SAME-OBJECT claim lines, its summary with a passed count, its `assertion <cond>` wording, `__ESBMC_assert`
messages, its own log lines, warnings and CWE tags); an alloca block ESBMC calls an
invalidated dynamic object is Vereda's expired stack object; tests needing flags Vereda lacks become FUTURE with a `// Needs:` line,
and so do tests still calling an `__ESBMC_*` or `__CPROVER_*` function after the renames
(Vereda supports only `__VERIFIER_*` builtins), which `tests/run.py` skips without running;
`--mark` flips the mode of tests Vereda currently disagrees with. Every test has a 300 s
timeout (`REGRESS_TIMEOUT`); a run that times out is skipped in any mode, and `--mark`
never changes a mode because of one. A run may write at most 256 MB to any file, its
output included (a loop unrolled under `--no-incremental-bmc` without `--unwind` prints
a line per iteration); one stopped there counts as timed out.
Every test also runs under a memory limit (`REGRESS_MEMORY_LIMIT`, 4096 MB of address
space); going past it fails the test, except a KNOWNBUG one, and `--mark` leaves its mode
alone. CI builds once, then runs the complete CTest inventory on four balanced
shards, each with four workers and the same timeout and memory limits. Main's
per-test stats guide longest-first placement; missing stats use a deterministic
complete partition. The required `regression` aggregate checks every shard and
the separate guard-mutation job, audits executed/skipped counts, rejects skipped
CORE tests, and merges the stats for bench. Ordinary and mutation builds use
persistent compiler caches.
When adding a flag that has an ESBMC equivalent, add it to the tables in that script.

With `REGRESS_STATS=<dir>` set, `tests/run.py` records each test's wall, walk and
solve time, peak memory and verdict there; `tests.yml` uploads them. `tests/bench.py
--clang <clang> --stats <base-dir> <head-dir> <base-bin> <head-bin>` picks the tests
whose numbers changed between two such runs and measures them again with both binaries
side by side (`--list <file>` measures a fixed list instead); it fails on a time, memory
or verdict regression (time: 1.5x and 2 s more, 4x and 0.5 s more, or 1.15x when
base takes 10 s or more). `tests.yml`'s `bench` job, which starts once `regression`
has passed on a pull request, takes the base's numbers from the Tests run on main
(running the base's suite itself when main has none), the head's from `regression`, and
comments only the tests that got better or worse. Small steps that each pass add up on main, so
the `Drift` workflow (`drift.yml`), after each Tests run on main, compares the medians of
the last 7 runs with those of the 7 runs up to a week earlier by the same margins
(`tests/drift.py <ref-dir> <cur-dir> [--ref-root <tree>]`, each directory holding one stats
directory per run; same verdict and fixture only) and keeps one open
`perf-drift` issue listing the tests that drifted.

## Architecture

One directory per stage under `src/`, all built into one static library `libvereda`;
`src/driver/main.cpp` links it and runs the stages. Data flows
`vereda → clang → ir → walker → solver → verdict/witness`, with the walker as the hub:
in one pass over the rolled IR it unrolls loops on the fly, walks calls in their own
frame, and drives `encode` (instruction → camada terms), `memory` (object/offset
pointers, byte arrays, known-byte map) and `checks` per instruction.

- `ir`: loads bitcode, runs the pass list, rejects `mustprogress`, turns irreducible
  CFGs into loops (FixIrreducible; one with a computed goto is still rejected),
  lowers indirect calls to tests and direct calls (as CBMC's remove_function_pointers),
  turns bodyless libm calls (sqrt, floor, ...) into LLVM intrinsics, scalarizes vectors,
  then links the C library models (`models/*.c`, built to `build/models-{32,64}.bc`)
  for the functions the program still calls without defining,
  builds debug-info maps. The only place that tracks LLVM API churn.
- `analysis`: the loops the walker replaces by their effect instead of unrolling them
  (`analysis/loops.h`, ESBMC's array loop summaries): SCEV gives the trip count and the
  header's values; the walker runs one iteration at a nondet index, which keeps the
  checks, and `memory` makes the array written a lambda (`Terms::lambda`).
- `encode/terms.*`: the term builder that hash-conses and folds as terms are built;
  `memory` builds through it too. A guard that folds to false prunes the branch.
- `checks`: each `Check` is a term satisfiable iff the property is violated, tagged with
  property and location; `id()` gives ESBMC's id (`main.assertion.1`, `main.unwind.0`).
  One walk serves all checks; the solver selects them via assumption literals.
- `witness`: consumes the `walker::Trace` and the solver model, never walker internals.
- IR a stage cannot handle throws `vereda::Unsupported` (`src/util/unsupported.h`) or
  returns an `llvm::Error`; the driver turns either into `VERIFICATION UNKNOWN`.

Layering rules from `docs/architecture.md`: a stage includes only stages to its left;
LLVM headers only in `ir`, `analysis`, `walker`, `encode`; camada headers only in
`encode`, `memory`, `checks`, `solver`. Directories listed there but absent (`scripts/`)
are created when that stage starts.

## Conventions

- Each header opens with a `// Stage <name>: ...` comment saying what it does.
- Comments are plain prose; don't add `ponytail:` tags (they were removed on purpose).
- Commit messages: short imperative subject, then a prose body explaining why and what
  changed in behaviour, no bullet lists.
- Record measurements and design decisions (including ones not adopted) as a new file
  `docs/survey/YYYY-MM-DD-short-title.md`, never by editing a shared file, so pull
  requests do not conflict.
- Always record follow-up ideas, deferred work, and remaining gaps as GitHub issues
  (`gh issue create`), and link those issue numbers in the survey entry or doc that
  identifies them (`Follow-up issues: #...`) so nothing stays tracked only in prose.


The repository root executable `vereda` compiles C and Rust and invokes
`vereda-bin` (in the build directory, or beside the installed script).
`vereda-wrapper.py -p property.prp --arch 64 task.c` supplies the SV-COMP
property, entry point, witness and incremental bound schedule. Explicit
Vereda flags can override the schedule. Property selection with
`vereda --property no-overflow` enables signed overflow and shift
instrumentation when no check flag is supplied. Public help shows frontend
flags followed by the Vereda option category; hidden help exposes LLVM options.

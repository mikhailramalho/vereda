# Clear disjoint in linked library models

Issue #1448 corrects the model premise in #1431. The statement in
`2026-12-10-keep-disjoint.md` that “the models are built at `-O0`” is
incomplete: CMake compiles at `-O0` and then runs mem2reg, SROA and
InstCombine (among other passes) before linking the model bitcode. That
InstCombine sees assumptions such as `nsw`, `noundef` and `samesign`.
A model's `disjoint` can therefore depend on assumptions Vereda later
removes. The old survey is left unchanged as a historical record.

`linkModels` already records the program's defined functions and identifies
newly linked model definitions. Clear `disjoint` while collecting those
model definitions, before adding their checks. Keep the whole-module
`stripUBAssumptions` call for the other assumptions. Program definitions
retain flags inferred after their input assumptions were stripped, preserving
#1431's SCEV array-loop summaries. No new tracking mechanism is needed.
Clearing this flag changes neither the OR's encoded value nor its operands;
it prevents SCEV from relying on a model's untrusted no-overlap promise.

## Reproduction and validation

Using `/home/mgadelha/tools/llvm-23/bin/llvm-dis build-codex/models-64.bc`
and searching for `or disjoint` finds 104 instructions. Eleven belong to
`asctime_r`, for decimal digits combined with 48. The IR regression
`tests/vereda/model_disjoint.ll` calls that model and adds a shifted i32
to a masked i32, which program-side InstCombine turns into `or disjoint`.
It uses `--dump-ir-only`, so the regression inspects IR rather than making
a verification verdict claim. There is no new C test.

Before the fix, its dump contains eleven `or disjoint i8` in `asctime_r`
and one `or disjoint i32` in `main`; the regression fails its model checks.
After the fix it contains eleven ordinary `or i8` in `asctime_r` and still
one `or disjoint i32` in `main`; the regression passes. The existing
`summary_disjoint_index` and `summary_disjoint_index_false` tests pass
for both pointer widths (SUCCESSFUL and FAILED respectively).

Build and tests run on CPUs 65–79. Configuration required explicitly
selecting the installed Rust 1.100.0 compiler under `.rustup`, built on
LLVM 23.1.5: the default snap path did not work here and the fallback
attempted an unavailable dependency download. LLVM/Clang are 23.1.6.
The requested odd/even ctest shards both exited zero: respectively
2,054 tests in 107.11 seconds (three skipped) and 2,053 tests in 123.07
seconds (two skipped), with no failures. The five targeted regressions
also passed. Full logs and limitations are recorded in `/tmp/1448-REPORT.md`;
the requested report directory was read-only in the sandbox.

Follow-up issues: none identified.

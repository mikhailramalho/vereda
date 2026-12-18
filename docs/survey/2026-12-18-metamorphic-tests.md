# Metamorphic testing of Vereda's regression suite

Measured on `main` (`2bcc43869`) with LLVM 23.1.6 across all CORE `.c` and `.i`
tests in `tests/vereda`, `tests/esbmc`, and `tests/esbmc-unix` (10,610 total
`RUN` executions), using `tests/metamorphic.py` on 40 CPUs with the standard
300 s timeout and 4,096 MB address-space limit.

## Transforms and meaning preservation

Each test is compiled with the same Clang 23 flags as `vereda.py`, verified
untransformed as a baseline on the same binary, and then verified under four
semantics-preserving transforms:

1. **`dead-used`**: appends an uncalled internal function `@meta_dead_fn`
   performing local `i32` arithmetic and calling `strlen` on a constant string
   literal `@meta_dead_str`, retained through `@llvm.compiler.used`. Because
   nothing calls `@meta_dead_fn` and no pointer to it is exposed to program
   code, it cannot execute on any path. Tests that use threads are skipped,
   since PR #2208 showed a retained `pthread_create` enables the thread model
   by design.
2. **`reorder`**: reverses the order of globals and of functions in the textual
   `.ll` module (renumbering unnamed numeric globals `@0`, `@1`, ... to remain
   valid LLVM IR). LLVM module order of definitions has no runtime semantics in
   C: functions and globals are referenced by symbol identity, not declaration
   order.
3. **`split`**: for single-file C tests, generates a shared header with
   prototypes and `extern` declarations of file-scope variables, keeps variable
   definitions (without `static`) and the entry function in `tu1.c`, moves every
   other defined function (without `static`/`inline`) into `tu2.c`, compiles
   both with Clang, and links them with `llvm-link` — exercising the exact
   multi-file path `vereda.py` uses. Because each file-scope variable retains a
   single definition in `tu1.c` and each function retains a single definition
   across the linked module, the linked program has the same objects and
   control flow as the single-file input. Tests with no non-entry functions,
   multi-file inputs, `--invariant-witness`, inline struct/enum variable
   definitions, macro-expanded definitions, `#undef` / mid-file `#define`, or
   split compilation failures are skipped and counted.
4. **`rename`**: renames every defined function and defined global in the `.ll`
   module to a fresh identifier (`meta_fn_N`, `meta_gv_N`), preserving `main`,
   the `--entry` target, `reach_error`, `__VERIFIER_*`, runtime/libc names,
   and `llvm.*` symbols. Alpha-renaming internal symbols preserves program
   semantics as long as no inline or module assembly refers to linker names and
   no external `--invariant-witness` matches by C identifier; such tests are
   skipped.

Transforms that change Vereda's behaviour by design (stripping debug info,
removing `!llvm.ident`, or changing `-m32`/`-m64`) are intentionally omitted,
as documented in PR #2208.

## Run times and summary counts

### `vereda` suite (7,958 CORE runs, 100 baseline-skipped, 593.3 s wall on 40 CPUs)

Baseline-skipped runs comprised 81 `--dump-smt-only`/`--dump-ir-only` tests,
14 runs with no verdict, 2 non-C `FILES:` tests (`rust_link`,
`loop_progress_location`), 1 unsupported-property test, and 2 runs whose
stderr-only witness-drop expectations are tested via `vereda.py`.

| Transform | Ran | Matched | Skipped | Verdict diffs | Timeout/OOM | Expect-only diffs | Sum of per-run wall |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `dead-used` | 7,056 | 7,038 | 802 | 17 | 0 | 1 | 2,312.2 s |
| `reorder` | 7,804 | 7,804 | 54 | 0 | 0 | 0 | 2,307.0 s |
| `split` | 3,054 | 3,048 | 4,804 | 2 | 1 | 3 | 2,244.1 s |
| `rename` | 5,586 | 5,574 | 2,272 | 1 | 0 | 11 | 1,313.6 s |

`split` skips in `vereda`: 4,606 had no non-entry functions, 50 used
`--invariant-witness`, 44 failed to compile/link cleanly after splitting, 38
had inline record/enum variable definitions, 25 had `#define` after the first
function, 22 had macro-expanded definitions, 16 were already multi-file, and 3
contained `#undef`.

### `esbmc` and `esbmc-unix` suites (2,652 CORE runs, 1 baseline-skipped, 291.5 s wall on 40 CPUs)

Because `vereda` finished in 9.9 minutes (well under 30 minutes), `esbmc` and
`esbmc-unix` were run as well (1 baseline-skipped test,
`esbmc/github_994-type-not-present`, intentionally tests a C compile error).

| Transform | Ran | Matched | Skipped | Verdict diffs | Timeout/OOM | Expect-only diffs | Sum of per-run wall |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `dead-used` | 2,506 | 2,503 | 145 | 3 | 0 | 0 | 529.0 s |
| `reorder` | 2,629 | 2,629 | 22 | 0 | 0 | 0 | 429.8 s |
| `split` | 595 | 579 | 2,056 | 0 | 0 | 16* | 559.8 s |
| `rename` | 2,277 | 2,277 | 374 | 0 | 0 | 0 | 415.7 s |

\*All 16 expect-only diffs in `esbmc` under `split` had identical verdicts and
differed only on `line +N` regexes in `EXPECT`; the runner's source-location
filter was updated to match `line +N` as well as `line N` and `line: N`.

Total wall time across all three suites (`vereda`, `esbmc`, `esbmc-unix`):
**884.8 s (14.7 minutes)** on 40 CPUs. `reorder` produced **zero** differences
across all 10,433 runs.

## Changed verdicts

Every test whose verdict changed (or timed out) under a variant is listed
below. All 23 changed-verdict runs fall into four root causes, plus one known
solver timeout.

| Test | Transform | Original | Variant | Right verdict (ASan+UBSan check) | Reproduces on `main` | Issue |
| --- | --- | --- | --- | --- | --- | --- |
| `esbmc/github_1539` | `dead-used` | `FAILED` | `SUCCESSFUL` | Original (`FAILED`); native passes with ASLR, C does not forbid `""` at `0x1000` | Yes | #2216 |
| `esbmc/github_1539_2` | `dead-used` | `FAILED` | `SUCCESSFUL` | Original (`FAILED`); same as above | Yes | #2216 |
| `esbmc/function_address_signal_sentinels_fail` | `dead-used` | `FAILED` | `SUCCESSFUL` | Original (`FAILED`); C does not forbid `handler` at `4096` | Yes | #2216 |
| `vereda/termination_fixed_cells_safe` (`@run1`, `@run2`) | `dead-used` | `SUCCESSFUL/TRUE` | `FAILED/UNKNOWN` | Original (`TRUE`); ASan+UBSan exits 0 | Yes | #2217 |
| `vereda/termination_variable_cells_safe` (`@run1`, `@run2`) | `dead-used` | `SUCCESSFUL/TRUE` | `FAILED/UNKNOWN` | Original (`TRUE`); ASan+UBSan exits 0 | Yes | #2217 |
| `vereda/termination_index_invariant_safe` (`@run1`, `@run2`) | `dead-used` | `SUCCESSFUL/TRUE` | `FAILED/UNKNOWN` | Original (`TRUE`); ASan+UBSan exits 0 | Yes | #2217 |
| `vereda/termination_index_negative_safe` (`@run1`, `@run2`) | `dead-used` | `SUCCESSFUL/TRUE` | `FAILED/UNKNOWN` | Original (`TRUE`); ASan+UBSan exits 0 | Yes | #2217 |
| `vereda/termination_index_odd_safe` (`@run1`, `@run2`) | `dead-used` | `SUCCESSFUL/TRUE` | `FAILED/UNKNOWN` | Original (`TRUE`); ASan+UBSan exits 0 | Yes | #2217 |
| `vereda/termination_assume_memory` (`@run3`, `@run4`) | `dead-used` | `SUCCESSFUL/TRUE` | `FAILED/UNKNOWN` | Original (`TRUE`); ASan+UBSan exits 0 | Yes | #2217 |
| `vereda/termination_exit_guard` (`@run1`, `@run2`) | `dead-used` | `SUCCESSFUL/TRUE` | `UNKNOWN/UNKNOWN` | Original (`TRUE`); ASan+UBSan exits 0 | Yes | #2217 |
| `vereda/termination_asm_call_memory` | `dead-used` | `SUCCESSFUL/TRUE` | `UNKNOWN/UNKNOWN` | Original (`TRUE`); ASan+UBSan exits 0 | Yes | #2217 |
| `vereda/termination_sprintf_locale_true` (`@run1`, `@run2`) | `dead-used` | `SUCCESSFUL/TRUE` | `UNKNOWN/UNKNOWN` | Original (`TRUE`); ASan+UBSan exits 0 | Yes | #2217 |
| `vereda/sc_posix_private_false` | `split` | `FAILED/FALSE_REACH` | `UNKNOWN/UNKNOWN` | Original (`FALSE_REACH`); ASan+UBSan hits `reach_error` (exit 42) | Yes | #2218 |
| `vereda/sc_posix_private_safe` | `split` | `SUCCESSFUL/TRUE` | `UNKNOWN/UNKNOWN` | Original (`TRUE`); ASan+UBSan exits 0 | Yes | #2218 |
| `vereda/termination_lasso_call_libname_unknown` | `rename` | `UNKNOWN/UNKNOWN` | `SUCCESSFUL/TRUE` | Variant (`TRUE`); ASan+UBSan exits 0 (original `UNKNOWN` is intentional) | Yes (by design) | — |
| `vereda/return_address@run2` | `split` | `SUCCESSFUL` (18.4 s) | `TIMEOUT` (>300 s) | Original (`SUCCESSFUL`); ASan+UBSan exits 0 | Yes | #1617 |

### 1. Wrong `VERIFICATION SUCCESSFUL` on `0x1000` / `4096` address checks under `dead-used` (#2216)

Reduced C reproducer (reproduces directly on `main` via `vereda.py`):

```c
#include <assert.h>
__attribute__((used)) static int dead(void) { return 1; }
int main(void) {
  char *str1 = "";
  char *str0 = (char *)0x1000;
  assert(str0 != str1);
  return 0;
}
```

Native check: compiling with `clang -fsanitize=address,undefined` runs cleanly
and exits 0 under Linux x86-64 ASLR (no UB or memory error), because the host
loader maps string literals and code well above `0x1000`. However, C does not
guarantee that an object or function cannot reside at `0x1000` (`4096`), so the
assertion is not valid in general; the original `VERIFICATION FAILED` verdict
is right and the variant's `VERIFICATION SUCCESSFUL` is a wrong TRUE.

Cause: `Memory::allocate` in `src/memory/memory.cpp` lays out all allocated
objects in a single strictly ordered chain starting above `0x0fff` (`4095`).
When `dead` is retained via `@llvm.compiler.used`, Vereda allocates its
`Kind::Code` object ahead of `str1` (or `handler` in
`function_address_signal_sentinels_fail`), emitting `0x0fff < base(dead)` and
`base(dead) + 1 < base(str1)`. That forces `base(str1) >= 0x1002`, making
`str1 == (char *)0x1000` unsatisfiable.

### 2. Termination proofs lost under `dead-used` (#2217)

Reduced C reproducers (both reproduce directly on `main` via `vereda.py`):

```c
// With --property termination --unwind 1:
// Original: VERIFICATION SUCCESSFUL / TRUE
// With dead: VERIFICATION FAILED (unwinding assertion) / UNKNOWN
extern unsigned __VERIFIER_nondet_uint(void);
__attribute__((used)) static int dead(void) { return 1; }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n & 1u) return 0;
  unsigned a[2] = {n, 0};
  while (a[1] != a[0]) a[1] += 2;
  return 0;
}
```

```c
// With --property-file termination.prp --unwind 3:
// Original: VERIFICATION SUCCESSFUL / TRUE
// With dead: VERIFICATION UNKNOWN
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void log_failure(int);
__attribute__((used)) static int dead(void) { return 1; }
int main(void) {
  unsigned n = __VERIFIER_nondet_int();
  if (n % 2) { log_failure(n); exit(1); }
  for (unsigned i = 0; i != n; i += 2) ;
  return 0;
}
```

Native check: compiling both programs (and their variants) with
`clang -fsanitize=address,undefined` using concrete even inputs exits 0 with no
sanitizer error; both programs terminate on every input, so the original `TRUE`
verdict is right.

Cause: `addressTaken(Module &m)` in `src/analysis/termination.cpp` checks
`f.hasAddressTaken()`, which returns `true` for an uncalled function referenced
only by `@llvm.compiler.used`. Setting `p.callbacks = true` then skips
`assumeExits` and `promoteInvariantCells` even on programs with zero external
calls (forcing the 6 stack-array tests to fall back to `--unwind 1` BMC and
report `VERIFICATION FAILED` / `UNKNOWN`), and refuses external calls as
potential callbacks on the remaining 3 tests (`TRUE` to `UNKNOWN`).

### 3. Multi-file `pthread_barrier_t` + `sem_t` rejected under `split` (#2218)

Reduced two-file C reproducer (reproduces directly on `main` via `vereda.py`
with `--property-file unreach-call.prp tu1.c tu2.c`):

```c
// tu1.c
#include <pthread.h>
#include <semaphore.h>
extern void reach_error(void);
extern void *worker(void *p);
int main(void) {
  pthread_t t;
  pthread_barrier_t b;
  sem_t s;
  pthread_create(&t, 0, worker, 0);
  pthread_barrier_init(&b, 0, 1);
  int r = pthread_barrier_wait(&b);
  sem_init(&s, 0, 1);
  sem_wait(&s);
  pthread_join(t, 0);
  if (r != PTHREAD_BARRIER_SERIAL_THREAD) reach_error();
  return 0;
}
```

```c
// tu2.c
void *worker(void *p) { return 0; }
```

Native check: compiling with `clang -fsanitize=address,undefined -pthread`
exits 0 cleanly on the safe variant (`sc_posix_private_safe`) and reaches
`reach_error()` (exit 42) on `sc_posix_private_false`, confirming the original
verdicts (`TRUE` and `FALSE_REACH`) are right.

Cause: on x86-64 glibc, `%union.pthread_barrier_t` and `%union.sem_t` both have
layout `type { i64, [24 x i8] }`. When `vereda.py` links multiple translation
units with `llvm-link`, LLVM's `IRMover` deduplicates isomorphic named struct
types, collapsing `%union.sem_t` into `%union.pthread_barrier_t`.
`namedSyncType` in `src/walker/walker.cpp` matches the LLVM struct type name on
the `alloca`, so it rejects `sem_init(&s, 0, 1)` with `synchronization storage
outside initialized scalar domain`.

### 4. Renaming `toascii` admits termination proof (`termination_lasso_call_libname_unknown`)

```c
int toascii(int c) { return (int)((unsigned)c + 1u); }
int main(void) {
  int x = 0;
  while (x != 300) x = toascii(x);
  return 0;
}
```

Native check: compiling both original and renamed versions with
`clang -fsanitize=address,undefined` exits 0 cleanly (terminates in 300
iterations with no UB), so the variant's `TRUE` is the true program behaviour.
The original `UNKNOWN` on `main` is an intentional sound conservatism: Vereda
refuses callees whose names match `TargetLibraryInfo` (`toascii`) because LLVM
`InstCombine` may rewrite calls by C library name. Renaming `toascii` to
`meta_fn_0` removes the library-name collision and lets Vereda prove `TRUE`.

### 5. Solver timeout on `vereda/return_address@run2` under `split` (#1617)

`return_address@run2` (`--no-incremental-bmc --unwind 5`) succeeds natively
under `clang -fsanitize=address,undefined` (exits 0) and on the untransformed
input (`VERIFICATION SUCCESSFUL`, 10.1 s standalone / 18.4 s under 40-CPU
load). Under `split`, the walk produces the same 2 checks and 6 symbols, but
the second TU's `assert` file string adds one extra global base (`base#8`),
pushing Bitwuzla past the 300 s limit. This is the same solver bottleneck
already tracked in #1617.

## Non-verdict expectation differences (same verdict)

A small number of runs preserved the exact verdict but differed on secondary
output expectations:

- `dead-used` on `vereda/ptr_relation_addresses_fail`: both runs report
  `VERIFICATION FAILED` on line 13, but allocating the dead globals prevents
  line 12 (`(char *)0x10 > (char *)0x20`) from folding away during the walk,
  adding a passing check and shifting line 13's property ID from `.1` to `.2`.
- `rename` on `vereda/demangle` (1 run) and 4 `witness_*_safe` tests (10
  runs): verdicts match, while expectations check either the demangled symbol
  name (`largest::largest`) or `type: loop_invariant` output whose C-name
  lookup (`VEREDA_WITNESS_DECLS`) uses the pre-rename global names.
- `split` on `vereda/witness_late_global_safe` (2 runs) and
  `vereda/witness_scalar_global@run2` (1 run): verdicts match; hoisting
  `extern unsigned later;` into the shared header makes `later` visible at
  `main`, and moving `count()` into a second TU without `--k-induction`
  (`VEREDA_WITNESS_DECLS`) omits its invariant from the witness YAML.

Follow-up issues: #2220

# Vereda

A bounded model checker for C and Rust that works on LLVM IR, with optional k-induction.
Vereda is Portuguese for a narrow trail: the walker follows every one through
the program.

## What it does

`vereda` compiles C with clang or Rust with rustc to LLVM bitcode, then the `vereda-bin` binary
walks the IR from the entry function. As it walks, it unrolls loops and
recursion and encodes each instruction as SMT terms through
[camada](https://github.com/mikhailramalho/camada). The solver then either
finds a counterexample or proves that none exists within the bound. Without
`--unwind`, Vereda checks bounds 1, 2, ... in turn (incremental BMC), resuming
the walk where the last bound stopped, until the verdict no longer depends on
the bound or bound 384 passes; `--no-incremental-bmc` instead unrolls each loop
until its next iteration is unreachable.

With `--k-induction`, each inconclusive base bound is followed by a separate
inductive step: havoc the loop state, assume the checked properties for k
iterations, and check the next. A successful step and base case prove safety;
a failed step only asks for a larger bound. This first version supports the
default checks and unreach-call, one unnested loop in the entry function,
acyclic calls without loops, and the memory writes `anyIteration` can havoc.
Allocation and lifetime changes in the loop are unsupported. Other cases keep
the BMC result, including UNKNOWN when no bound suffices. Explicit unwinding
bounds cannot be combined with this flag; a violation witness comes only from
the base case.

Supported today:

- Properties: reachability of `reach_error`/`__VERIFIER_error`/`__assert_fail`,
  `__VERIFIER_assert`, plus unwinding and recursion assertions that check the
  bound was enough. The wrapper selects SV-COMP property files for unreach-call,
  no-overflow, termination, valid-memsafety, valid-memcleanup and no-data-race.
  Termination can be proved by ranking or complete unwinding and refuted by
  a checked non-terminating execution.
- SV-COMP's `__VERIFIER_nondet_*` and `__VERIFIER_assume`, and `abort`/`exit`.
- Stack allocations and VLAs above the target's `PTRDIFF_MAX` are reported as
  `alloca: size exceeds PTRDIFF_MAX`; exactly the limit remains valid.
- Integers, pointers, structs and arrays in byte-addressed memory; `malloc`,
  `calloc`, `free`, `memcpy`, `memmove`, `memset`.
- Several C files, linked with llvm-link.
- Solvers: Bitwuzla (default), Z3, cvc5.

Anything else, such as floats, function pointers, threads or unmodelled
library calls, ends the run with `VERIFICATION UNKNOWN` and names what was
missing. General memory safety and concurrency checks are
planned (`docs/plan.md`, section 9).

## Build

Requires CMake 3.24 or later and the development packages for zlib, libxml2
and zstd (for LLVM) and GMP and MPFR (for camada's solvers), plus 32-bit libc
headers for `-m32` tests; on Debian/Ubuntu:
`zlib1g-dev libxml2-dev libzstd-dev libgmp-dev libmpfr-dev gcc-multilib`.

```sh
cmake -S . -B build -G Ninja -DDOWNLOAD_DEPENDENCIES=ON
ninja -C build
ctest --test-dir build
```

Vereda needs LLVM 23. `DOWNLOAD_DEPENDENCIES=ON` uses an installed LLVM 23 in
`/usr/lib/llvm-23`, as apt.llvm.org's `llvm-23-dev` and `clang-23` packages
install it. Without one, it fetches the pinned LLVM 23 release. It builds with
the LLVM's own clang, and its lld when there is one, unless you name a
compiler: the release's libraries are LTO bitcode, and the models' bitcode
must match the LLVM version. It fetches the camada release either way (Linux
x86_64 only), and mimalloc's sources, built into the binary in place of
glibc's malloc. Downloads go to `build/deps`, or to `$VEREDA_DEPS_DIR` when
set, which lets build directories and worktrees share one copy. A `LLVM_DIR`,
`camada_DIR` or `MIMALLOC_SOURCE_DIR` given on the command line is used
instead of a download; an empty `MIMALLOC_SOURCE_DIR` keeps glibc's malloc.
With it off, set `LLVM_DIR` (LLVM 23) and `camada_DIR` to installed
copies, and `MIMALLOC_SOURCE_DIR` to use mimalloc.

Rust needs a rustc built on LLVM 23 (`rustc -vV` shows it), so that its bitcode
matches; 1.100.0 is the tested one. CMake uses `rustc` from PATH when it is one,
or `-DRUSTC_EXECUTABLE=/path/to/rustc`. With `DOWNLOAD_DEPENDENCIES=ON`, a missing
or other system rustc makes it download the pinned 1.100.0 compiler and standard
library from static.rust-lang.org, verify their SHA-256 hashes, and install them
under the dependency directory.
This does not change rustup or install Cargo. Without downloads, supply a rustc
built on LLVM 23. The selected path is saved beside the binary for the front end.

CMake keeps a build directory's first compiler. If you switch
`DOWNLOAD_DEPENDENCIES` on in an existing build directory, reconfigure with
`cmake --fresh` or the link fails with "file format not recognized". The same
goes for a build directory configured with an older LLVM, which now fails to
configure.

## Run

```sh
./vereda file.c --unwind 5
./vereda file.rs --unwind 5
```

The C compiler defaults to `CLANG`, then the LLVM compiler recorded by CMake,
then `clang` on PATH. Use `--clang <path>` to override it. Its major version must
match the verifier's LLVM version; multi-file inputs use its sibling `llvm-link`.

The version banner comes before compilation and includes the executable's
build commit immediately after the camada version. Rebuilding refreshes the
short commit hash; builds without Git metadata report `commit unknown`.

`vereda` takes C (`.c`, `.i`), Rust (`.rs`) or IR (`.ll`, `.bc`) inputs and its own
flags (`--clang`, `--rustc`, `--bin`, `-m32`/`-m64`, `-I`, `-D`, `--keep-ir`,
`-v`, and the checks it compiles in with clang's
sanitizers: `--ub-signed-overflow-check`, `--unsigned-overflow-check`,
`--ub-shift-check`, `--overflow-check` for both overflow checks, and
`--ub-checks`), and forwards everything else to the binary. Each check flag
checks one thing and takes `=true` or `=false`; the last one naming a check
wins. `--ub-checks` turns on every opt-in undefined-behaviour check: signed
overflow, shifts, floating-point to integer conversions, count-zero builtins,
alignment, uninitialised reads and data races. It stands for those seven flags in its
place, so `--ub-checks --ub-shift-check=false` leaves shifts out, an earlier
`--ub-shift-check=false` is overridden, and `--ub-checks=false` turns all seven
off. Like the sanitizer flags, it needs C input to turn a check on; on IR input
vereda forwards the four sanitizer flags to the binary, which leaves out the
traps of a kind turned off. Unsigned
arithmetic wraps by definition (C11 6.2.5p9), so its check has no `ub-`
prefix. Unlike ESBMC's `--overflow-check`, which checks signed overflow,
shifts and floating-point to integer conversions, Vereda's checks signed and
unsigned overflow only; `tests/import_esbmc.py` translates ESBMC's flags.
`vereda -h` lists both sets.

Rust source is compiled with edition 2024, debug info, no optimisation,
checked integer arithmetic and `panic=abort`. Ordinary `fn main()` and
`#![no_main]` programs with a C entry point are accepted; verification enters
the source main directly, bypassing Rust runtime startup. `--keep-ir` also
works for Rust. `--rustc` (or `$RUSTC`) overrides CMake's compiler, and must
still be built on LLVM 23. Rust source currently targets the 64-bit host;
`-m32`, C sanitizer flags, C property files, `-I` and `-D` are rejected.
Cargo projects and external Rust crates are not built by this driver.

A Rust program's IR only declares the standard library functions rustc did
not instantiate in it (`Vec`'s growth path, for one). `vereda` links their
bodies in from the bitcode the sysroot's rlibs carry: every crate but `std`,
`compiler_builtins`, `panic_unwind`, `test` and `proc_macro`, merged once per
compiler into `rust-std-<hash>.bc` beside the binary. This needs `llvm-ar`,
`llvm-objcopy` and `llvm-link` beside clang; without them, or without bitcode
in the rlibs, it warns and such calls stay bodyless.

The main verifier flags:

| Flag | Meaning |
|------|---------|
| `--unwind N` | Check one bound: loop iterations and recursion depth N (without explicit global or per-loop bounds, Vereda checks bounds incrementally) |
| `--unwindsetname F:I:N,...` | Unwind loop `I` of function `F` `N` times instead of `--unwind`, as ESBMC's flag; loops number from 0 in each function in the order of their back edges, an inner loop before the loop around it, as ESBMC counts them and as their unwinding assertions say, and `F` may be clang's USR (`c:@F@F#`) |
| `--no-unwinding-assertions` | Assume loops and recursion end within the bound instead of checking it (unsound: a violation past the bound is missed, so SUCCESSFUL no longer means the program is safe); incremental BMC still uses the unwinding assertions to pick the bound, as ESBMC does |
| `--no-summarize-array-loops` | Unroll the counting loops that only write `a[i]`, check or count, which are otherwise replaced by their effect (ESBMC replaces those that only check or count only under `--summarize-array-loops`) |
| `--incremental-bmc`, `--max-k-step N`, `--k-step N`, `--unlimited-k-steps` | Try bounds 1, 2, ... (by the step, up to 384 or N) until the verdict does not depend on the bound; the default without `--unwind` |
| `--invariant-witness FILE` | With `--k-induction`, propose YAML `loop_invariant` claims in `c_expression` format for a single C input. Requires PyYAML. The base case and step check each imported predicate. |
| `--k-induction` | After each base bound, try an inductive safety proof from arbitrary loop state; see the supported scope above |
| `--simple-path` | With `--k-induction` for unreach-call, exclude repeated states in the step for audited single loops with integer registers and fixed global addresses. Other loops retain ordinary induction. Pairwise comparisons grow quadratically with the bound. |
| `--no-incremental-bmc` | Check one bound: unroll until the next iteration is unreachable, or to `--unwind` |
| `--show-library-states` | Show Rust standard-library states in counterexamples |
| `--multi-property` | Check every property instead of stopping at the first violation |
| `--witness FILE` | Write a data race as two targets in one final segment (YAML 2.4) or the first counterexample reaching `reach_error` as a violation witness (YAML 2.0), and with `--witness-specification` a successful answer as a correctness witness with any exportable checked loop invariants; `-` is standard output |
| `--entry F` | Entry function (default `main`) |
| `--error-call NAME` | Fail at a call to NAME without walking its body |
| `--termination` | Select termination analysis |
| `--memory-cleanup-check` | Check all live allocations at program end |
| `--runtime-checks=false` | Disable modeled runtime preconditions; individual UB flags select instrumentation |
| `--sanitizer-checks=false` | Disable compiled arithmetic sanitizer failures |
| `--invalid-free-check` | Check frees independently of dereferences |
| `--memory-event-checks` | Check memory obligations against completed thread events |
| `--no-abnormal-memory-leak` | Exclude abnormal exits from unreachable leak checking |
| `--witness-specification FILE` | The SV-COMP property file whose CHECK lines the witness names; with it, a proof writes a correctness witness |
| `--witness-invariants=false` | Leave source loop invariants out of correctness witnesses |
| `--violation-witness=false` | Write no violation witness |
| `--prune-const-writes` | End a path that writes into a constant object instead of reporting it |
| `--force-malloc-success` | `malloc` never returns null |
| `--no-assertions` | Disable user assertion checks; unwinding and recursion checks remain enabled |
| `--error-label L` | Report reaching the C label `L` as a failed assertion, `error label`, as ESBMC's `--error-label` (off with `--no-assertions`) |
| `--ub-pointer-check` | Check writes into string literals and const objects, and invalid frees (default on; `=false` disables) |
| `--ub-pointer-relation-check` | Check that `<`, `<=`, `>` and `>=` on C pointers compare pointers into one object or one past its end, ESBMC's `same-object-violation`; made only with `--ub-pointer-check` (default on; `=false` disables, as ESBMC's `--no-pointer-relation-check`) |
| `--ub-div-by-zero-check` | Check integer division/remainder by zero (default on for C and IR inputs; `=false` disables) |
| `--ub-count-zero-check` | Check undefined zero arguments to `clz`/`ctz` builtins and LLVM count intrinsics; defined-zero variants remain valid (opt-in) |
| `--ub-float-cast-overflow-check` | Check out-of-range floating-point to integer conversions (opt-in) |
| `--ub-alignment-check` | Check alignment of typed memory accesses (opt-in) |
| `--ub-uninit-check` | Check reads of uninitialised local values and memory (opt-in) |
| `--ub-signed-overflow-check`, `--unsigned-overflow-check`, `--ub-shift-check`, `--overflow-check` | On IR input, `=false` leaves out the sanitizer traps of that kind compiled into the IR, and a branch that also checks a kind still on keeps its trap; `--overflow-check` stands for both overflow flags, and the later flag decides. With none of them every trap is checked |
| `--memory-leak-check` | Request leak checking; currently errors because it is not implemented |
| `--ub-data-race-check` | Check for conflicting concurrent shared accesses under sequential consistency. The SV-COMP wrapper selects only races and prints `FALSE_DATARACE`. |
| `--deadlock-check` | Check global deadlock for finite SC programs with mutexes and joins. Enabled threads prevent deadlock. Other synchronization and atomic regions give UNKNOWN. |
| `--vla-size-check` | Report zero or negative VLA dimensions (undefined behaviour), and stack allocations above `PTRDIFF_MAX` (an implementation limit; their paths still end at the allocation). Default on under standard checks; `=false` disables both. |
| `--unlimited-scanf-check` | Report a `%s` or `%[` of no width that `scanf` or `fscanf` reads, since some input overflows any object (default on; `=false` disables) |
| `--solver bitwuzla\|z3\|cvc5` | SMT solver |
| `--incremental-solver` | Keep one incremental solver across checks and bounds (with `bv-cnf-scope=permanent` on Bitwuzla) instead of a fresh one per solving phase |
| `--fresh-solver` | Force a fresh Bitwuzla instance for the first solve and each solving phase of resumed incremental-BMC bounds |
| `--dump-ir-only`, `--dump-ir-too` | Print the IR after the pass list, then stop or verify |
| `--dump-smt-only`, `--dump-smt-too` | Print the formula as SMT-LIB, then stop or solve; under incremental BMC, each bound's formula after a `; bound k` line (`--dump-smt-only` goes on until the walk finishes every loop or to the largest bound, `--max-k-step`; under `--unlimited-k-steps` it warns and goes on until stopped) |
| `--dump-dir D` | Write the dumps to files in `D` instead of printing them |

Assertions, the current pointer checks, integer division/remainder-by-zero checks,
and unwinding checks are enabled by default. The pointer checks include ESBMC's
checks on `free` and `realloc`: a pointer made from an integer, one into a
non-heap object or into the middle of a heap object, and a second free. Pointer
bounds and lifetime checks are part of pointer checking. Signed overflow,
unsigned overflow and shift instrumentation are opt-in through the frontend
flags above; existing Rust overflow and bounds panics remain program failures.
Leak, race and deadlock flags are disabled by default. Unsupported program
shapes produce UNKNOWN. Termination is a separate mode and conflicts with
safety-check requests and `--no-unwinding-assertions`. The wrapper selects the
check set for a property file; the binary has no property selector.
An `[INFO] Checks:` line before the walk names the checks the run counts,
each after the flag that controls it: `assertions`, `unwinding-assertions`,
`pointer`, `div-by-zero` and `vla-size` by default, then the opt-in ones given
(`signed-overflow`, `unsigned-overflow`, `shift`, `float-cast-overflow`,
`count-zero`, `alignment`, `uninit`); for selected check flags, `reach-error` or
`valid-free` and the selected memory checks. Run on IR directly, the binary
also lists the sanitizer checks whose traps the IR holds.

The run ends with a counterexample for each violation, a results list and
one of `VERIFICATION SUCCESSFUL` (exit 0), `VERIFICATION FAILED` (exit 1) or
`VERIFICATION UNKNOWN` (exit 2):

```
[RESULTS]
loop_unwind_false.c, function main
  FAILED       [main.assertion.1]  line 10  unwinding assertion loop 0

Properties: 1 checked, 0 passed, 1 failed, 0 not checked

VERIFICATION FAILED
```

Stage activity and loop unwinding use `[PROGRESS]`; target, timings and memory
use `[INFO]`; warnings use `[WARNING]`. A `[COUNTEREXAMPLE]` contains plain
assumption and state blocks, with binary values as inline comments,
followed by the violated property. `[RESULTS]` always appears for a verdict,
including successful runs with no remaining checks. Its counts describe
properties decided by the solver; checks resolved during the walk do not
appear in that table. An UNKNOWN verdict gives its reason instead of counts.
Property IDs, exit codes and the final `VERIFICATION ...` and SV-COMP verdict
lines are unchanged.

A run that ends in an error instead of a verdict (a bad option, an input that
cannot be loaded, a failed compile) exits with 6, as in ESBMC.

## Tests

A test is a C or IR file under `tests/<suite>/`, or
`tests/<suite>/<name>/main.c` for a test with several files. Its comment
header says how to run it and what to expect:

```c
// RUN: --unwind 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// MODE: FUTURE          (optional: CORE, THOROUGH, KNOWNBUG, FUTURE)
// FILES: helper.c       (optional: extra sources next to the test)
```

IR tests use `;` instead of `//`. `ctest -L <suite>` runs one suite, and
`ctest -R <suite>/<name>` runs one test. KNOWNBUG and FUTURE tests must fail;
a run that passes asks to be promoted to CORE.

`tests/import_esbmc.py <esbmc>/regression [suite ...]` copies ESBMC's C
tests into this format, translating the flags Vereda has. Tests that need any
other flag become FUTURE.

## Documentation

- `docs/plan.md`: goals, design and milestones.
- `docs/architecture.md`: the stages under `src/`, their interfaces and
  layering rules.
- `docs/survey/`: dated measurements and the design decisions made from
  them, one file per entry.

## License

Apache License 2.0; see `LICENSE`.


The repository root executable `vereda` compiles C and Rust and invokes
`vereda-bin` (in the build directory, or beside the installed script).
`vereda-wrapper.py -p property.prp --arch 64 task.c` supplies the SV-COMP
property, entry point, witness and incremental bound schedule. Explicit
Vereda flags can override the schedule. For no-overflow, the wrapper requests
signed overflow and shift instrumentation. It maps property files to general
flags and converts generic results back to SV-COMP verdict words. Public help shows frontend
flags followed by the Vereda option category; hidden help exposes LLVM options.

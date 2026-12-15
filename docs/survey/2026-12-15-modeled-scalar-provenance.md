# Modeled scalar return provenance (#1754)

The source still contains the declaration refusal described after #1741 in
`storedProvenance`. A scalar returned by printf, scanf or an ordinary bodyless
function has no recognized source there, although the walker binds a fresh
scalar. Memory-free scalar intrinsics are also refused instead of following
their arguments. The loop-transition analysis therefore conservatively reports
that these stores may introduce pointer edges.

There is an intervening architectural change: safety k-induction now uses
`headerWrites` and `inductionState`, rather than the older transition's refusal
policy. The focused C examples already prove with both the unchanged source
and the supplied main binary. This change must not be credited with those
existing safety proofs. The analysis regression reproduces the classification
failure directly; the old assertion that an ordinary bodyless scalar return
necessarily carries provenance is updated.

## Return sources

The classification follows the binding sites in the walker and encoder, rather
than C return types or readonly attributes:

* Fresh: verifier scalar nondeterminism and ordinary bodyless declarations,
  including formatted output results and scanf's assignment count. The
  encoder's objectsize and is.constant results are constants and also have
  no incoming provenance. A call can still havoc memory independently.
* Argument-derived: memory-free scalar LLVM intrinsics. Traverse every actual,
  preserving the existing conservative handling of pointers, loads and owner
  formals. Metadata is not a scalar provenance source. Memory-copy and set
  return models return their destination, so their arguments remain relevant
  even for a mismatched scalar declaration.
* Memory-derived: string operations, object-size queries used by realloc, and
  the internal locale query. Keep these conservative. Their state dependencies
  are not justified by a readonly declaration.
* Unknown: other internal helpers, memory-dependent intrinsics and calls that
  do not bind a scalar result. Unsupported calls still refuse when reached.

Defined callees retain the traversal of all normal returns and all actuals
from the complete scanned graph. The exact-call-site requirement remains.
Pointer and aggregate returns are not admitted by this scalar classification.
No checks, memory effects, lifetime policies or base-case semantics are removed.

## Header-state correctness

The new header analysis had a related gap: it treated every integer store as
unable to add pointer edges, even a ptrtoint or a load of an encoded address.
It now uses the same provenance proof after collecting all call sites. A
pointer-derived integer can therefore disable the finite initial pointer
closure and select the existing broader header havoc. Fresh scalar sources
can retain the finite closure. This tightens the header audit instead of
assuming that an integer type proves absence of provenance.

Applying that audit without a memory-source proof lost two existing printf
counter proofs. Their counters are loads from private scalar globals. Add a
small inductive domain for those cells: require local linkage, a literal scalar
initializer, and only direct, simple, type-matched load/store uses. Inspect
all stores and every actual in the entire module, including stem calls. Start
with all eligible cells and repeatedly remove cells whose transfers can
introduce provenance. The remaining mutually dependent cells preserve absence
of provenance from initialization onward. This is a greatest fixed point over
a finite set, with no iteration cutoff. An escaped address disqualifies the
cell. Internal library state is excluded because of implicit walker writes;
modules containing inline assembly are excluded because assembly can name a
global without an LLVM use. Locals, arrays and fields remain conservative.
This restores the counter proofs without accepting arbitrary integer loads.

The analysis tests check both policies for ordinary declarations, formatted
I/O, fresh and pointer-derived intrinsic arguments, and readonly memory and
internal state queries. They also check private-cell recurrences, a helper
called with a pointer-derived stem actual and a scalar loop actual, escaped
cells, propagation when an unsafe cell is removed, assembly, and library state.
The three C safe/FAILED pairs cover formatted scalar
returns, argument-derived byte swaps and memory-derived string lengths. A
conditional opaque callback writes an observed local; each FAILED twin reads
that retained effect two iterations later. Each pair runs at both pointer
widths under the unreach-call property. Native builtin implementations select
a finite concrete execution without undefined external function calls.

## Validation

The LLVM 23 build succeeds. The focused analysis test and all six C tests
pass; each C test runs at both widths. The unchanged source and supplied main
binary also return SUCCESSFUL for each safe example and FAILED for each twin.
The meaningful before/after change is the analysis classification, rather than
a new safety verdict from these examples.

A fixed sample of 32 relevant tasks uses the first RUN line of the external
induction tests, all six new tests, and formatted-input memory tests, plus the
two printf-counter cases. Main and
the change agree on every result: 15 SUCCESSFUL, 14 FAILED and 3 UNKNOWN. Every
result matches its task expectation; no definitive answer is lost. Concurrent
controllers initially removed each other's temporary IR because their process
namespaces differ. Isolated temporary directories resolved those run errors.

All six new C tests compile with Clang 21 ASan and UBSan for both widths; that
compiler supplies the i386 sanitizer runtime missing from the LLVM 23 bundle.
Every 64-bit native safe execution exits zero and every twin exits one through
reach_error, without sanitizer diagnostics. Leak detection is disabled because
LeakSanitizer cannot operate under the sandbox's ptrace. Every 32-bit native
execution is killed by SIGSYS, including an unsanitized control executable.
Consequently native i386 agreement cannot be verified in this sandbox. All six
i386 sanitizer binaries additionally agree under qemu-i386 (safe exit zero,
FAILED twin exit one); this is emulated execution, not a native substitute.

Both requested vereda ctest halves reach their 295-second process limit and
exit 137 before a normal summary. Half 1 completes 1,945 of 3,256 cases (1,914
passed, 28 skipped, three reported failures). Its native ASan exporter test
passes when exempt from the inherited verifier memory cap; its two printf
counter failures pass after the private-cell proof. Half 2 completes 3,255 of
3,256 cases (3,143 passed, 111 skipped, one reported failure). The guarded
witness test also passes when verifier processes are capped separately from
native sanitizers. All 19 final focused checks pass, including both widths of
the new pairs, the analysis regression and existing printf safe/false/format
cases. The six cases interrupted at the first half's cutoff pass on sequential
rerun. The remaining accumulator test hits the same deadline again when rerun
alone. The first half also leaves 1,305 cases unstarted. The suite therefore
cannot be reported as a complete pass.

Follow-up issues: memory-derived scalar provenance needs a separate proof of its loaded bytes or result range; aggregate returns and memory-dependent intrinsics remain conservative; extending the private-cell proof to locals, arrays and fields needs further work; persistent heap closure remains with #1108 and #1440.

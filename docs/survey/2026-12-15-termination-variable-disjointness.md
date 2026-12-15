# Termination-copy disjointness for variable indices (#1831)

The fixed-cell proof from #1767 rejects an entire stack allocation on a
variable GEP. The new safe regression reproduces the gap: an even limit
and a counter occupy columns zero and one of a two-row array, while each
iteration writes column two of an arbitrary row. Main answers UNKNOWN at
unwind one in both data models. The variable write cannot affect either
fixed cell, but the previous use audit could not express that fact.

## Implemented mechanism

On the independent termination copy, collect every GEP as an affine byte
offset using the data layout. Represent a reachable address by its
constant residue and a power-of-two divisor of its variable part. Each
GEP adds its constant offset and intersects the divisor with the trailing
zero count of every variable coefficient. Composition deliberately loses
correlations; it can refuse a proof but cannot manufacture disjointness.

Arithmetic is modulo the pointer width. The divisor also divides that
modulus, so the proof holds after arbitrary index truncation, negative
indices, and wraparound. For example, byte offsets 16*i+8 cannot equal
zero or four modulo either supported pointer width. In contrast,
12*i+8 can wrap to either residue zero or four: ordinary integer stride
reasoning would incorrectly exclude some aliases. The proof declines a
layout whose pointer and index widths differ, since the walker advances
offsets at pointer width.

Retain the existing common integer type and whole-byte access checks.
Variable accesses additionally require a power-of-two byte width, a
constant part aligned to that width, and variable strides preserving that
alignment. Equal-width aligned cells can overlap only when their starting
addresses are equal. A fixed cell may be promoted only when its residue
differs from every variable access modulo that access's divisor. Include
loads as well as stores: after redirecting a fixed cell's stores, an
unpromoted aliasing load would otherwise observe stale memory.

Variable accesses remain in memory; no address-validity assumption is
introduced and no path is deleted. Constant cells still require in-bounds
offsets, a dominating initializer, and the previous lifetime audit. Every
pointer use must be accounted for. Escapes, unsupported operations,
volatile accesses, mixed widths, and possible aliases continue to refuse
the affected proof. Promotion, undef/poison checks, fresh analyses, call
audits, and preservation of the original module remain unchanged.

This is the smallest useful general version of the new mechanism: it
proves separation from arbitrary variable indices without enumerating
their values. It does not yet promote a cell whose own address varies.

## Escaped heap cells: remaining design

Heap escape requires more than admitting an allocation call as another
root. A pointer stored in a global, reloaded through a slot, selected by a
phi, or passed through a callee can introduce another writer. The current
local all-users audit cannot see those accesses. Simply accepting malloc,
ignoring a pointer store, or trusting LLVM noalias/capture annotations
would be unsound on the weakened copy.

The next step should build a closed points-to graph over allocation
instances, global objects, pointer slots, GEPs, selects, phis, arguments,
and returns. Propagate all possible object/residue pairs to a fixed point;
use an unknown target for unresolved sources rather than dropping an
alternative. Audit every reachable access and call against each candidate
cell. A write or read with an unknown target prevents promotion. An escape
into a completely audited slot can then preserve a proof; an escape to an
unmodelled call cannot. Distinct allocation instances give disjoint
objects, while this change's modular domain separates cells within one
object. Recursively allocated objects must not be merged into a single
fixed cell.

Retain allocation failure paths. Require successful allocation and
initialization to dominate all redirected reads, and account for free,
realloc, and lifetime reuse before promoting a heap cell. Calls need
complete effects over their points-to alternatives; a function attribute
alone cannot discharge this obligation. The existing recurrent-memory
audit has useful alias and lifetime machinery, but its prohibition on
heap-to-global escapes is precisely a restriction this design must replace
with a whole-program proof. No escaped-heap promotion is claimed here.

## Validation

The new C pair runs with the termination property file at -m32 and -m64.
The safe case changes UNKNOWN to TRUE at unwind one. Changing only the
variable write's column to zero permits a reset of the counter: both main
and the new binary answer FAILED / FALSE_TERMINATION at unwind four.
Explicit initialization of the other cells and declaration at function
entry keep the counterexample within the existing repeated-state audit.

Sixteen direct IR cases cover both widths, variable reads and writes,
disjoint and overlapping columns, and power-of-two versus non-power-of-two
row strides. They also check that termination analysis never mutates the
original module. Arbitrary indices in these tests include out-of-bounds
and wrapping values, so inbounds promises cannot justify the result.

For comparison with the supplied main binary, select the first two RUN
lines of each C file in the following families, sort by filename, and take
the first 60 runs: termination_fixed_cells, termination_lasso_heap,
termination_loop_cell, termination_loop_heap_slot,
termination_pointer_phi_heap, and termination_private_cell. This is 30
files, each in both data models. All 60 verdicts agree: 22 TRUE, 16
FALSE_TERMINATION, and 22 UNKNOWN. There is no wrong or lost answer in this
sample. No performance measurements were requested or used.

The existing termination_private_cell_assume_safe test expects TRUE but
both binaries return UNKNOWN in both data models. Its prepared IR has a
nondeterministic byte store before the later whole-integer stores and
loads. The current mixed-width gate refuses this object. Recovering that
case requires proving that the earlier partial initialization is
overwritten before any relevant read; it is not spatially disjoint. The
expectation is retained, and this separate pre-existing gap is recorded.

Both C files compile with Clang 21 at -O0 under ASan+UBSan in both data
models. LLVM 23's installed distribution lacks the i386 sanitizer runtime,
so the installed system compiler supplies the native checks. Leak
checking is disabled because this environment blocks its required tracing;
address and undefined-behavior instrumentation remain enabled. Native
64-bit execution exits normally for the safe case and continues looping
until the subprocess deadline for the false case, with no sanitizer
diagnostics. Both native 32-bit executions die with SIGSYS before a result;
native ILP32 agreement remains unverified. No emulated result substitutes
for that missing check.

The requested two ctest halves each selected 3,252 tests and reached their
prescribed outer deadline after 1,004 and 1,234 completed tests. They did
not produce full-label summaries. The five focused tests all pass. Two
existing tests initially failed because the outer verifier address-space
cap also limited their native sanitizer children; both pass in an
uncapped-native rerun with verifier children still capped. The second half
also reached an existing test-runner unit's individual deadline; that unit
passes on a standalone retry with its original configuration. Full-label
validation remains incomplete under the requested outer deadlines.

Follow-up issues: prove escaped heap cells through a closed points-to and lifetime audit; promote cells with invariant variable addresses; recover overwritten partial initialization before homogeneous-cell promotion; verify native ILP32 sanitizer execution in an environment permitting i386 system calls.

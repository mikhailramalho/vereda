# Ranking synthesis refusals and compulsory object-offset ranks

The supplied gap list predates several proof routes. At baseline 513e994cb,
18 of a seeded 80 expected-true gaps prove and 62 reach the 120-second deadline.
The residual problem is not absence of linear or lexicographic synthesis.

## Reproducible diagnosis

Filter gap-best.tsv for termination, expected true, and the crafted,
crafted-lit, memory-alloca, 15, nla, dietlibc, recursive and recursive-simple
families (with their original directory prefixes). Sort by task name, sample
80 of the 161 eligible rows with Python Random(20261220), then sort again.
Use each YAML data model, k-induction and the termination property file.
Runs use six workers on CPUs 72–79 with 120-second wall deadlines and 8 GiB
address-space limits. These are diagnostic timings on a shared host.

A second baseline build adds temporary logging at ranking admission,
transition extraction, observation collection, coefficient solving and solver
queries. Cap only its subsequent bounded walk at one. It reproduces all 18
proofs and completes every rejected synthesis attempt without a solver timeout
or UNKNOWN solver answer. The temporary logging is removed from the patch.
The worktree report records all 80 task identities, first reasons and evidence.

| First reason | Tasks |
| --- | ---: |
| Second pointer formal rejected before relation construction | 25 |
| Moving pointer PHI rejected with an opaque byte root | 6 |
| Supporting invariant or nested transition too weak | 15 |
| Richer template needed on the admitted relation | 9 |
| Modular infinite execution in a supplied true task | 4 |
| Decreasing indexed memory cell absent from observations | 1 |
| Recursive call graph rejected before synthesis | 2 |
| Already proved | 18 |

The first two rows form the largest group for one general mechanism. The
fixed-cell checker intentionally requires stable addresses and at most one
opaque root. Merely removing its checks would neither establish a sound alias
model nor retain caller facts about strings. A moving cursor is a different
observation from a fixed byte cell.

Among the admitted relations, an empty coefficient cone is measured evidence
against the supplied observations and supporting facts, not evidence that the
program diverges. Zero-step stutters in the doubling and divided-step examples
are excluded by reachable initialization facts that this checker loses.
The array12 and array16 examples lose the initialized element sign/parity;
LexIndexValue observes k but omits the changing cell a[k]. Conversely the
TelAviv minimum example observes both fixed cells, including its stack-backed
twin: its missing ingredient is a min expression, not cell extraction.
The Addition examples already have tail recursion lowered to loops: one
loses its nonnegative caller restriction, while the other needs an
absolute-value/piecewise measure. EvenOdd and McCarthy91 are still declined
by the call-graph audit. The synthesizer has no fixed tuple-length limit, so
these results do not justify simply adding a fourth lexicographic component.

The nonlinear label also hides a semantic distinction. With k = INT_MAX,
cohencu2's signed polynomial comparison cannot fail under modular arithmetic.
A mathematical-integer proof does not transfer to that execution. The same
choice defeats cohencu4, cohencu5 and sqrt1. In both Dijkstra tasks, the first
refusal is instead the unreachable zero-step stutter; their later guards
also admit a modular infinite execution at n=0 and k=INT_MAX. No new proof
assumes signed-overflow freedom. Polynomial identities and reachable invariants
would still be needed in other examples even under a different overflow rule.

## A solver-checked projection of compulsory accesses

For a header pointer PHI, require a unique latch whose incoming value adds
a constant nonzero byte stride d to that same PHI. Require compulsory simple
byte accesses through constant byte offsets from the PHI. Pointer and index
widths must agree. Every continuing iteration then performs an access at offset o
of the same object and updates o to o+d modulo 2^w. Calls and enclosed loops
retain their independent termination obligations.

Under the termination property's permitted in-bounds-access premise, o cannot
equal 2^w-1: even an object of the largest representable size has no byte at
that offset. This reasoning uses object-relative offsets, not absolute virtual
addresses or a presumed sentinel. It needs no root separation, memory contents,
caller invariant, or signed-overflow assumption.

For odd d, multiplication by d permutes the w-bit words. The finite
unsigned rank is d-inverse times (2^w-1-o), modulo 2^w. For every offset other
than the excluded one, a step reduces that rank by one without rank wrap.
Parameterize o as (2^w-1)-d*r to avoid a dense inverse multiplier in SMT.
Check that the actual modular pointer update agrees with decoding r-1, that
the unsigned lower-bound obligation is unsatisfiable, and that the guarded
failure of strict descent is unsatisfiable. Any inconclusive query declines
this proof. The projection havocs all other state and preserves the original
pointer width. Conditional increments, resets, and non-compulsory loads cannot
supply this transition. An even stride needs a compulsory window of
g = gcd(d, 2^w) consecutive bytes. Such a window excludes the highest offset quotient for every low-bit
residue. Apply the same rank to the quotient of the window start offset by g,
with odd stride d/g. The solver checks the full-width update after decoding
the rank and an arbitrary invariant low-bit residue. Sparse even-stride
accesses remain refused: their orbit need not encounter an excluded offset.
A byte store supplies exactly the same necessary bound as a byte load.

Dominance proves most compulsory accesses. For a short-circuit boolean-PHI
join, remove the access block and propagate possible boolean values through
an acyclic iteration. Constants and PHIs supply a two-bit domain; every other
condition permits both outcomes, including undef and poison. Merging loses
correlations conservatively. A remaining backedge or unsupported cycle declines
this check. Thus a false PHI arm cannot fabricate a bypass, while the negative
control's true arm retains its real access-free backedge.

The mechanism runs before the fixed-root audit in walker/ranking.cpp. This
keeps symbolic terms and solver callbacks in the walker, as the architecture
requires, and preserves the existing synthesis path for other loops.

## ESBMC reference

The local ESBMC implementation was inspected without modification or copying.
Its ranking_synthesis.cpp constructs guard-derived candidates, checks decrease
and boundedness, and tries two- and three-component lexicographic tuples.
compute_safe_derefs requires invariant dereference addresses, distinct
allocation provenance and disjoint cells; write-only targets have a separate
elision audit. That is a useful reference for fixed cells, but it does not
supply the compulsory moving-cursor projection here.

For invariant failures, collect_seeds and synthesize_invariant gather constant
prefix assignments and path atoms, then discard non-inductive candidates.
Their widened-arithmetic proof obligations must not be imported as an
assumption of non-wrapping source arithmetic in Vereda. For recursion,
prove_self_recursion_terminates constructs per-call parameter obligations for
an admitted self-recursive guard shape; it is not a general mutual-recursion
or nested-call summary engine. For nesting, loop_skipt supplies modified-symbol
information to prefix walkers and the body parser; the latter summarizes admitted
strict-monotone inner loops and declines unsupported effects. Andersen's loop-allocation site nodes and the
k-induction write-footprint/havoc machinery provide the memory-effect reference;
a may-points-to set is not a single-object invariant. The transition-system
extractor separates prefix, pre-state, body definitions and back guard. Its
single-loop extraction seam is a useful comparison, not evidence that its
current implementation proves these 80 tasks. No ESBMC or competitor binaries
were run for this change, and the TSV times do not identify winning internal
proof components.

## Paired measurement and validation

Select 30 false controls and 30 already-proved true controls from nightly
50573653417, with independently seeded Random(20261220) streams over sorted
correct results. One true control duplicates a row of the 80; replace it using
the continuing stream over unused eligible tasks. The final sample contains
140 distinct tasks. Both binaries stay in their original build directories
beside their library models. Every paired run uses the YAML data model,
k-induction, the termination property file, a 120-second wall limit and an
8 GiB address-space cap, on CPUs 72–79 with at most six verifier processes.
These are descriptive measurements on a shared host.

| Sample | Main correct | New correct | Gained | Lost | Wrong |
| --- | ---: | ---: | ---: | ---: | ---: |
| 80 sampled true tasks | 18 | 46 | 28 | 0 | 0 |
| 30 false controls | 30 | 30 | 0 | 0 | 0 |
| 30 previously proved true controls | 30 | 30 | 0 | 0 | 0 |
| Total | 78 | 106 | 28 | 0 | 0 |

All 28 gains come from the 31 pointer-audit refusals. The remaining three are
strpbrk, openbsd_cstrstr and substring. Their remaining inner/indexed or mixed
cursor relations do not meet this projection's full-width, constant-stride
premises. Among the 80, the final unanswered results are 33 deadline timeouts
and one address-space exhaustion in McCarthy91. None is treated as a proof.
Wrong counts compare with supplied labels; no independent witness validator
or competitor binary was run. Final measurements use one unchanged source
and executable, verified by hashes; development comparisons are excluded.

The focused set passes 44/44 configurations. The expanded termination/ranking
group reports 100% tests passed, 0 tests failed out of 1330, with 1271 passes
and 59 existing skips. No new regression is skipped. All newly added C variants
compile and execute natively with ASan+UBSan on the 64-bit host: twelve positive
variants return normally, while the conditional-step and reset controls repeat
for a bounded observation without diagnostics. Native 32-bit sanitizer runs
were not performed; verifier regressions cover both data models. An LLVM control
allows a true PHI arm to bypass every access and must decline a termination rank.
The existing object-walk FUTURE regression is promoted after gaining a proof;
the odd-stride zero-scan cases move to a positive fixture, while sparse even
strides retain UNKNOWN.

The isolated broad first shard completes 4501 configurations: 4440 passes,
60 skips and one failure in sc_native. Its native sc_barrier_input_false replay
exceeds its internal ten-second limit both in the shard and alone. That test
compiles native pthread code and never invokes the verifier; its source is
unchanged. The second shard reaches 4237/4501 before the required 295-second
kill deadline, with 4173 passes, 64 skips and no observed failure. There is no
full-suite pass: 264 configurations remain unverified by these shards. The
worktree report preserves the per-task table, exact summary lines and limits.

Follow-up issues: none

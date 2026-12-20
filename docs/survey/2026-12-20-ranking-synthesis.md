# Ranking synthesis refusals and compulsory object-offset orbits

The historical gap list predates several proof routes. At baseline 513e994cb,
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
All 80 task identities, first reasons and evidence were recorded.

| First reason | Tasks |
| --- | ---: |
| Second pointer formal rejected before relation construction | 25 |
| Moving pointer PHI rejected with an opaque byte root | 6 |
| Supporting invariant or nested transition too weak | 15 |
| Richer template needed on the admitted relation | 9 |
| Modular infinite execution in a historical true task | 4 |
| Decreasing indexed memory cell absent from observations | 1 |
| Recursive call graph rejected before synthesis | 2 |
| Already proved | 18 |

The first two rows form the largest group for one general mechanism. The
fixed-cell checker intentionally requires stable addresses and at most one
opaque root. Merely removing its checks would neither establish a sound alias
model nor retain caller facts about strings. A moving cursor is a different
observation from a fixed byte cell.

Among the admitted relations, an empty coefficient cone is measured evidence
against the available observations and supporting facts, not evidence that the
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

## Compulsory byte-access orbit certificate

This is a structural certificate, not solver-checked decrease. Its gate requires
an address-space-zero pointer PHI in the loop header, a single latch, and a latch
value that is exactly a byte GEP of that PHI with one constant nonzero index.
Pointer and index widths must agree. Resets, select/PHI latch values and
conditional steps fail that gate. Follow constant byte GEPs from the header PHI
and require simple byte reads or writes covering a consecutive window of
g = gcd(d, 2^w) offsets, each executed on every backedge.

The PHI's offsets follow o0 + n*d modulo 2^w in one object. This orbit visits
every offset in its residue class modulo g. Translating by the constant window
origin preserves that fact. Eventually the window start lies in
[2^w-g, 2^w-1], so one of the required bytes has offset 2^w-1. Even an object
with the largest representable size has no byte at that offset. Termination
proofs may assume in-bounds accesses, hence no infinite execution meeting that
premise exists. Signed-overflow freedom is not assumed. Children and callees
retain their independent termination obligations.

Compulsory-access detection first uses dominance. For short-circuit joins,
remove the access block and propagate possible boolean PHI values through an
acyclic iteration. Unknown conditions permit both edges, including undef/poison;
merging loses correlations conservatively. A surviving backedge or unsupported
cycle declines this check. A true PHI arm allowing an access-free backedge is
retained by the negative regression.

The old solver queries checked identities of an artificial rank encoding,
without any program state or loop guard. They did not establish this certificate
and have been removed. No rank expression is constructed or exported, whether
through witness invariants or ranking output. In particular there is no formula
based on the PHI's own offset that would be wrong for p[1] or a shifted window
p[5], p[6]. The driver identifies this path as an object-offset orbit proof,
rather than claiming a linear ranking. Witness handling receives only the
boolean termination result, and termination witnesses contain no rank invariant.
The new nonzero-delta regression covers both shifted-access examples at both
data models.

The certificate remains before the fixed-root audit in walker/ranking.cpp.
Without a caller analysis, its DominatorTree is reused by the ordinary ranking
fallback instead of being built a second time.

The odd-stride configurations of ranking_zero_scan_refuse.c from #2252 move to
ranking_zero_scan_unseeded_safe.c because termination proofs may assume in-bounds
accesses, including when selected with --property termination. An installed zero
is unnecessary for that orbit proof, even if an alias overwrites a former
sentinel. The sparse even-stride configurations remain conservative refusals.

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

## Historical paired measurement and validation

The following comparison measures 8c12a67ac against baseline 513e994cb.
The correction validation below is separate and does not repeat that comparison.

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
Wrong counts compare with task labels; no independent witness validator
or competitor binary was run. Those measurements used one unchanged source
and executable, verified by hashes; development comparisons are excluded.

The focused set passes 44/44 configurations. The expanded termination/ranking
group gives 100% tests passed, 0 tests failed out of 1330, with 1271 passes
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
recorded diagnosis includes per-task evidence and validation limits.

## Orbit-certificate correction validation

The corrected implementation rebuilds successfully. The previous 44 focused
configurations and four new nonzero-delta configurations pass, 48/48 total.
The termination/ranking group gives 100% tests passed, 0 tests failed out of
1334: 1275 pass and 59 existing configurations skip. Both new C variants also
compile and run with ASan+UBSan, return zero and produce no diagnostics.

Rechecking only the 46 previously proved members of the 80-task sample retains
all 28 gains and all 18 existing proofs. Each run uses its original data model,
k-induction, the termination property file, a 120-second wall limit and an
8 GiB address-space cap, on CPUs 72–79 with at most six processes. The remaining
34 sampled tasks, the 60 controls and baseline are not rerun for this correction.
The earlier broad-suite limits above remain unchanged.

Follow-up issues: none

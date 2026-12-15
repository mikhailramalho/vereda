# Projecting checked relations through merged exits

Issue #1711 extends the export-only projection introduced by #1686 and
PR #1697. The old code accepted only a single-input LCSSA phi directly
following its defining loop header. For each fact it could eliminate at
most one additional counter. Neither restriction is needed for soundness.

## Exact projection

A checked header predicate holds for that visit's immutable SSA header
values throughout the iteration and after an exit. It therefore also
holds on a body exit dominated by the header. This does not establish the
same predicate for an incremented body value.

The exporter follows exit-copy and merge phis to header snapshots. The
receiving copy must dominate the later header; each snapshot's header
must dominate its incoming edge and belong to an earlier loop. Every
incoming path must supply a supported snapshot. Constant bypasses,
updated body expressions, empty copies and cyclic copy chains prevent
projection. A later checked equality recovers the copy in terms of the
current counters. Each incoming snapshot is substituted separately. Only
predicates present on every incoming path survive. Agreement compares
affine polynomials modulo their bit width, including reordered terms and
differently grouped literal constants; the allowed sets, guards and
remainders must agree too.

Several hidden integer header phis are eliminated by unit-pivot Gaussian
elimination over the original bit-vector ring. An unconditional checked
singleton equality can solve a counter only when its coefficient is odd.
Each substitution updates the remaining equations and facts, so a later
pivot cannot reintroduce a previously removed counter. Intermediate
projections remain available. Guarded equalities, remainders, products,
memory claims and non-affine witness expressions cannot supply pivots.
Projected facts retain their original allowed sets, guards and remainders.

For example, checked equalities `i = u + x`, `u = v`, `v = x` eliminate
three hidden counters from a range on `i`. If the later equality says the
exit copy is `k + j`, the resulting range constrains `2*(k + j)`, with all
operations wrapping at the original width. No division by two occurs.

The ordinary source renderer still checks every remaining name, scope,
width and debug assignment. This transformation runs after proof and
adds no hypothesis to verification. Initiation, preservation and safety
checks are unchanged.

## Regression checks

The focused IR test reproduces the old failure using two exit-copy chains
and three hidden counters. It also checks direct merges, distinct
snapshots with agreeing projections, disagreement, constant bypasses,
updated body values, cyclic copies, non-unit pivots, conditional and
remainder equalities, and preservation of guarded remainder facts. A
row-dependent case requires substitution into the remaining equations
before a later odd pivot of -3 can eliminate the final counter.

The larger C pair has an optional early exit from its first loop and overwrites
two counters before the later loop. The safe case requires a projected
annotation; its twin reaches `reach_error` for input two. A separate
annotation audit executes both exits, zero-trip loops and boundary inputs,
evaluates every exported predicate at each visited header, and rejects
two spurious later states.

The ten focused CTest entries passed. Main and the changed binary both
prove the safe C fixture by induction and find the failing twin in both
data models. Main emits twelve annotations for the safe fixture, only
two at the later loop. The changed exporter emits twenty-one, including
eleven at the later loop. The nine added annotations project the checked
first-loop conjunction rather than reusing the overwritten source names.

All four C fixtures were compiled with Clang 21 and ASan plus UBSan at ILP32
and LP64. The safe execution returns normally; the twin reaches the error
for input two. The annotation audit also passed with both sanitizers at
both widths. Clang 21 supplies the ILP32 sanitizer runtime absent from the
pinned Clang 23 installation; verification uses Clang 23. Direct ILP32
execution is blocked by the host with SIGSYS, so the sanitized ILP32
executions use qemu-i386. LP64 executions are native. Thus direct native
ILP32 execution remains an environmental limitation, not an established
sanitizer result on this host.

A smaller safe/failing C pair isolates merged exits without the additional
counter assertion. For its safe case, main exports nine annotations and
the changed build fourteen, at both ILP32 and LP64. Under the ESBMC profile
below, main gives UNKNOWN with four of six properties passed and two
unknown. Projection gives SUCCESSFUL with all six properties passed in
both models, with an inductive step at bound two. The failing twin gives
FAILED on both builds in both models and produces no loop annotations.
These confirmations are separate from the benchmark counts.

## Loop-invgen sample

All twenty-nine loop-invgen unreach-call tasks with an expected verdict
were compared against the supplied main binary, using their declared
models and k-induction through bound ten. Both builds give twenty-eight
SUCCESSFUL verdicts and the expected FAILED verdict for id_trans. Each
build has twenty-four induction proofs and four complete unwindings.
No safety answer was lost or contradicted.

Every nonempty induction witness was submitted to ESBMC 8.8.0, with
correctness-witness validation, k-induction through bound ten,
unreachability-intrinsic recognition, standard checks disabled and
multi-property reporting. A confirmation requires SUCCESSFUL and all
properties passed, rather than the exit code or a successful step alone.
ESBMC warns that unwinding assertions are disabled and a loop was cut
short under these settings. The results below refer to that validation
profile. Empty witnesses remain in the induction denominator.

| Build | Induction proofs | Nonempty witnesses | Annotations | Confirmed |
| --- | ---: | ---: | ---: | ---: |
| Supplied main | 24 | 14 | 50 | 4 |
| Changed | 24 | 14 | 52 | 4 |

The extra annotations occur in fragtest_simple and string_concat-noarr.
The four confirmed cases are MADWiFi-encode_ie_ok, NetBSD_loop, half_2
and id_build, with respectively three, three, five and three properties
passed on each build. This sample establishes additional export coverage,
not an increase in confirmed witnesses.

Both builds remain UNKNOWN on apache-escape-absolute, apache-get-tag,
fragtest_simple, nest-if3 and sendmail-close-angle. Both reach the external
validation limit on SpamAssassin-loop, heapsort, nested6 and nested9.
The latter witnesses have identical annotation sequences between builds;
serial retries remain inconclusive and share a result only for identical
sequences on the same input and data model. ESBMC cannot locate the injection sites in
string_concat-noarr on either build. These outcomes do not establish a
rejected invariant.

## Broader regression run

Both requested label halves reached the specified external limit before
CTest produced aggregate summaries. The first completed 1,263 of 3,255
selected tests, with 1,237 passed, 25 skipped and one internal timeout.
The second completed 1,294 of 3,255, with 1,271 passed, 21 skipped and two
internal timeouts. These are partial suite results. The internal timeouts
were test_configurations, memory_addresses and source_invariants. All
three pass when retried serially with their existing checks and limits.
The complete full suite was not established within the requested caps.

Follow-up issues: project updated exit expressions and non-unit modular systems; resolve inconclusive validations and injection sites (#1712); finish full-suite and direct native ILP32 sanitizer validation on suitable runners.

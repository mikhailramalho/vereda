# Array invariants on the original #1439 draw

**Recommendation for review** — pair checked written ranges with an affine
accumulator candidate. Four cases already have simple constant fills and
need only constant increments on reachable paths (`s4if`, `s5if`,
`zero_sum_const1`, `res2o`). Extending that design to conditional maps,
bounds and reversed indices brings the target to 13. A separate alternative
is polynomial prefixes for seven predecessor recurrences. No new technique
was implemented or selected here.

## Which tasks count

The [first-obstacle survey](2026-12-10-settled-root-choices.md) gives
aggregate counts. The [40-source study](2026-12-11-array-content-invariants.md)
sampled a different population. For this audit take the ReachSafety-Arrays
unreach-call XML from run 48519044651 in document order, retain the 258 runs
with TIMEOUT or OUT OF MEMORY status, then take Python
`random.Random(1383).sample(rows, 60)` with a fresh generator. The SHA-256
of the resulting 60 YAML paths relative to `c`, one LF after each, is
`f25fe6f76d5ee90d56e436964388b647cd2790469b0789fb88a42e9aa924cad2`.
Numbers below are one-based positions in that draw.

The archived Vereda logs give **I** for 32 inconclusive steps and **N** for
19 refusals mentioning a possibly null base. These match #1438's two counts.
Use its observation that all 19 reach an inconclusive step after settling
allocation choices. This is a reconstruction. The archive predates #1409
and the original per-task #1409 transcript was unavailable. Outside these
51 the archive has four structure refusals (7 sep, 20 max40-1, 36 xor4,
38 xor5) where #1438 reports three and one missing step answer. The five
external-call refusals are 26 single_elem_safe, 40 flag_loopdep,
51 array_ptr_single_elem_init-1, 52 base_case and 58 break-1. Neither
overflow category enters this denominator.

Checked all 60 YAML inputs at sv-benchmarks `eb5dbd4c2173` with Clang 23,
`-m32 --property-file properties/unreach-call.prp --incremental-bmc --k-induction
--max-k-step 1`, 30 s KILL guard and 8 GiB address space per run. The bound
isolates the first step including retries. UNKNOWN here says nothing about
later bounds. Compare the supplied main `d7e67cdc8` and the unchanged
worktree verifier `79346ef2b`. Both already include the
[checked prefixes](2026-12-12-written-prefixes.md) missing in #1409.

Both runs gave one SUCCESSFUL and 59 UNKNOWN, with identical per-task
verdicts and no disagreement with the YAML on the sole answer. All 51
had an inconclusive step before retries. Among the other nine, sep and
xor5 now also reach that step, max40-1 and xor4 still stop on structure,
and the five external calls still block induction.

## Coverage by obligation

Each row assigns the whole task to one proof design. Reach means that the
listed facts express the content argument, subject to proving the scalar,
address and frame obligations below. Counts are source audits, not predicted
solver verdicts. The first row includes one existing proof. The five cases in the last row before the total
expect a bug and cannot be gains for a sound safety invariant.

| Required facts | I | N | Total | Main logged a prefix proposal |
|---|---:|---:|---:|---:|
| Pointwise predicates on written ranges | 9 | 6 | 15 | 6 |
| Predicates on scanned ranges guarded by the search result | 2 | 0 | 2 | 1 |
| Closed forms from predecessor stores | 4 | 3 | 7 | 3 |
| Pointwise facts plus scalar affine equalities or bounds | 3 | 10 | 13 | 12 |
| Additional relations or aggregates outside these designs | 9 | 0 | 9 | 3 |
| Expected false | 5 | 0 | 5 | 3 |
| Total | 32 | 19 | 51 | 28 |

Thus the broad written-range design addresses 15/51, up to 14 additional
cases. With scan predicates it addresses 17, with polynomial synthesis as
well 24, and with the affine extension too 37 (18 I and all 19 N).
These are cumulative, with 36 open targets among 45 unanswered true tasks
at the first bound. The current pass logs a proposal in 28 tasks
but proves only `break-2` (task 9). In task 32, `condn`, the retry explicitly
drops a prefix. In task 22, `s4if`, the check count rises from two to three and
the step remains inconclusive. A log line can also refer to an unrelated
writer or a store whose expression the walker cannot translate.

### Audit of the 51 source bodies

The table omits directory prefixes and the common `.yml` suffix. I and N
apply to every entry in their column.

| I | N | Sufficient content argument or remaining obstacle |
|---|---|---|
| 9 break-2 | | Field equals 10 through index 500000 inclusive. Already proved on retry. |
| 2 array_mul_init | | At each index either a=b or b=a². The two stores share one short choice. |
| 4 array_init_nondet_vars | | From index 1, value ≥ index+2 by both input guards. |
| | 16 condm, 32 condn | After the second pass store 2 or 1 by parity, or clamp to N respectively. |
| 34 standard_partition_ground-2 | | Nonnegative prefix of bb ends at output counter b, with b ≤ input cursor. |
| 18 mbpr2, 35 mbpr3, 24 mbpr5 | | Compose residue classes across passes. Each final lane holds zero or at least two. |
| 42 nr3, 46 nr5 | 57 pnr4 | Prove each lane of a complete tile. For pnr4 zero is replaced by 10, so each lane is nonzero. |
| | 37 tcpy, 48 revcpyswp2 | Two ends copy the same source index, or two swaps restore reversed copies. Keep both arrays across the first swap. |
| | 50 rew | Completed prefix equals 3. The speculative zero at the next cell lies outside it. |
| 31 sanfoundry_10_ground | | Before the first match every element differs from the key. The shift leaves that prefix intact. |
| 39 standard_password_ground | | A still-true result implies equality on the scanned prefix of two independent inputs. |
| 27 standard_seq_init_ground | | Element j equals 7+j, implying adjacent order. |
| 17 ifeqn1, 21 eqn2, 14 ifeqn3 | | For d=1,2,3 respectively, a[j]=2d(j+1), b[j]=1+d·j(j+1). |
| | 23 pcomp, 59 ifcomp, 30 ifncomp | Use d=3 above and c[j]=j³, with an extra N in ifncomp. |
| | 15 modn, 29 modp | Count to N, then store N%N or N and test the remainder. Need N positive. |
| | 22 s4if, 47 s5if | Fill with d=4 or 5. The multiply branch is unreachable and sum=d·i. |
| | 41 zero_sum_const1, 54 res2o | Unit fills give i then SIZE−i, or i, N+i, 2N+i in successive scans. |
| | 33 s2lif, 60 s3lif, 43 s32if | Rewrite ones to 3, 4, 4 respectively, then sum as above. |
| | 44 brs5 | Each term lies in [0,5]. Establish the reset at i=0 and bound sum by 5i thereafter. |
| 6 sina2, 45 sina4 | | Sum of ones equals N. Map to N+1, then in sina4 copy with another increment. |
| 55 array_init_both_ends_multiple_sum | | a[i]=b[N−1−i]=i, hence the scalar total stays zero. |
| 8 zero_sum5, 28 zero_sum4 | | Repeated scans of arbitrary shorts need a shared prefix sum or a proof pairing complete traversals. |
| 5 array24_pattern, 10 array17_pattern, 25 array22_pattern | | Two-dimensional interior count or cancellation across diagonals or row ends, including the shared center. |
| 11 array6_pattern, 12 array2_pattern | | Opposite neighbor updates or reversed increments. Prove cancellation after widening, including the signed minimum case. |
| 19 relax-2-2, 49 partial_mod_count_limited_base | | Relate two scans across a possible deletion, or preserve the number of zeros between writer and reader. |
| 1 standard_copy8_ground-2, 13 standard_copy7_ground-1 | | False. Last copy overwrites the chain with independent data. |
| 3 array_range_init, 53 array1_pattern_buggy, 56 sorting_selectionsort_2_ground | | False. First zero at 10001, exceptional index 42, or selecting a maximum before checking ascending order. |

## Comparing techniques on the same denominator

### Checked ranges and scalar consequences

[Loops::summary](../../src/analysis/loops.h) replaces a loop with its effect
only when trip count, iteration independence and checks permit.
[Candidate generation](../../src/analysis/candidates.cpp) instead proposes a
single simple integer store indexed by a sole header counter in a flat loop.
[Walk::writtenPrefix](../../src/walker/walker.cpp) checks
entry and back edges against the snapshot. Its expression builder handles
stable values, same-index loads and simple arithmetic, with special mask
bounds. A conditional write can refute a proposal. A lambda describes an
array value and does not discover an invariant.

A useful first slice of the 13 affine cases needs no polynomial discovery.
For a completed constant fill, propose at the reader header

    0 ≤ i ≤ n
    all j in [0,n) satisfy load(A,j) = d
    S = S_entry + extend(i) * extend(d)

Use the actual accumulator width, conversions and sign of the update.
Bind S to the current scalar or the exact memory cell (including sum[0]).
Keep the ordinary body and prove that its real load, branch and update
preserve the conjunction. The two guarded sums take the addition edge
because the loaded element is d. For zero_sum_const1 use a negative delta
on the second pass. For res2o carry the checked exit equality into the
next entry, with immutable snapshots of N and the arrays. Independent
bounds on i and S lose the link at exit. Do not substitute a constant for
a load throughout the program based on the writer syntax.

Of the remaining nine affine cases, modn and modp need scalar-to-array
transfer and exact remainder semantics, s2lif, s3lif and s32if need a
guarded update, sina2 and sina4 need the computed total in a later map,
brs5 needs a guarded inequality, and the two-ended sum needs reversed
indexing. For the separate seven recurrence cases, generate polynomial
claims by discrete differences. For example the change in
1+3j(j+1) from j−1 to j is 6j, precisely a[j−1]. Its value at j−1 is
the difference between consecutive cubes. Check both the seed (inside
or outside the loop) and each transition in the program's arithmetic.

### ESBMC-style exact transformation

Two archived ESBMC 8.8.0 BenchExec runs with `-s kinduction` match all 60
YAML paths in the Arrays unreach-call XML. On the 51, run 48352229797 has
51 timeouts and run 48352295211 has 49 timeouts and two memory outs
(break-2 and standard_password_ground). **0/32 I and 0/19 N answered in
each**. These are whole-tool observations. They do not isolate which passes
ran or establish an expressiveness limit.

The [ESBMC matcher](https://github.com/esbmc/esbmc/blob/92aa759bd4272662eb3c31a1b20e2e763b6fef9e/src/goto-programs/goto_array_loop_summary.cpp)
checks a counter-indexed direct array symbol, one numeric write, no reads
of other elements of that destination, and invariant deltas for auxiliary
scalar updates. A representative arbitrary iteration retains body checks.
An array lambda uses the old value outside the written range or on skipped
iterations and distinct nondeterministic elements where needed.
[Affine synthesis](https://github.com/esbmc/esbmc/blob/92aa759bd4272662eb3c31a1b20e2e763b6fef9e/src/goto-programs/goto_invariant_synthesis.h)
likewise needs an invariant addend. An indexed load is not syntactically
constant even after an earlier fill.

At the literal source level **zero complete new proof patterns** fit that
restricted writer alone. For example break-2 has a field and break,
array_init_nondet_vars filters each fresh input, standard_seq_init_ground
reads a predecessor and condn writes through a pointer. There are partial
matches such as the forward fill in the two-ended sum. A specific extension
to proved heap roots, same-cell conditionals and disjoint fixed tiles or
two disjoint ends targets **6** directly (I 42,46 and N 16,32,37,57).
For 57 preserve independent choices within each tile. This count excludes
multiple destinations, filtered choices, self-reads of uninitialized lanes,
overlapping iterations, reductions and scans. These six overlap the 15
writer cases. A summary can also accelerate a reachable bug search only
if the original violating execution can be recovered.

### CPAchecker-style refinement and array abstraction

CPAchecker 4.2.2's distribution documents continuously refined invariants
in `NEWS.md` and exposes separate mechanisms in `doc/ConfigurationOptions.txt`
([release](https://doi.org/10.5281/zenodo.17777566)). The entries for
`bmc.invariantGenerationStrategy` and
`invariantGeneration.kInduction.guessCandidatesFromCFA` include reached-set
information, induction, assumption edges and linear templates.
`analysis.useArrayAbstraction` delegates a transformed program to an analysis.
It has separate imprecision and counterexample checking options. In contrast,
`cpa.predicate.useQuantifiersOnArrays` concerns heap encoding. None of those
switches specifies synthesis of the aggregates above. The
[earlier local run](2026-12-07-invariant-generators.md) on s1if was UNKNOWN
and is outside this draw. No matching CPAchecker result table was available.

Refining only scalar intervals adds **0** missing content predicates.
With an invariant generator feeding the current checked prefix family,
the evidence here is still one proof. A more precise generator could
derive the accumulator relations after a fill establishes the loads.
A concrete Vereda design inspired by the transformation option is to track
one arbitrary immutable index q and the value at q for each relevant array.
On a store to k, update the tracked value exactly when k=q. A read elsewhere
can be overapproximated by a fresh value. Keep all possible aliases, scalar
updates, guards and safety checks. To prove a universal claim test its
failure at q, leaving q unrestricted across runs. For reversed copies
track the corresponding source at n−1−q, proving the mapping and stability
of n first. Shared nondeterministic choices stay shared.

With the predicates in the table this addresses **17** (11 I, 6 N),
including the two scans. For password, result and q<i imply equality of
the two tracked cells. For the shift, q<pos rules out writes at q.
This is a proposed abstraction with an explicit domain, not a claim about
CPAchecker's internal transformation or its verdicts. A fixed q gives no
information about a whole sum. To use these facts in a reduction first
discharge the universal writer lemma, then instantiate it at the arbitrary
reader cursor. Never move q to the current cursor while retaining its old
value. Refinement could then supply the same 13 affine obligations as above.

## Proof boundary and acceptance criteria

* Establish every candidate on all entries and prove preservation on every
  actual back edge. For a universal conclusion ask for a fresh violating
  index anywhere in the post-range, including unchanged old cells. Instantiate
  preconditions only where justified. A finite subset of universal hypotheses
  weakens the premise, so UNSAT still suffices. For an oriented equality use
  a lambda over the snapshot. For rew leave the unclaimed suffix arbitrary.
  For a relational predicate keep the actual correlation or use sound
  instances. Do not fix an arbitrary unknown cell to a convenient value.
* Check address capacity, byte order, width, signedness, branch coverage,
  frame and lifetime separately. Preserve uninitialized data and provenance
  checks. The mbpr passes self-read lanes before all lanes have been written,
  task 4 lacks a positive VLA bound, and some long long allocations bound N
  using sizeof(int). No memory safety inference follows from the YAML.
  Keep wrap, widening and any enabled overflow checks in the obligations.
* A rejected or unknown lemma invalidates all dependent steps. Retain
  ordinary base checking through the proof bound. Only reachable violations
  of the original property justify FAILED. Replay any abstract trace on the
  concrete program. The five false tasks remain negative controls.
* For a future implementation first test a guarded constant fill and sum
  with a twin changing one interior element. Also test a skipped store,
  zero trips, a clobber through an alias, a changed bound between scans and
  a narrowed accumulator. Require both machine models and concrete sanitizer
  runs before counting new proofs.

Follow-up issues: choose between checked affine reductions, wider range predicates, polynomial recurrence synthesis and array abstraction for #1439. Track aggregate cancellation and cross-scan count relations separately.

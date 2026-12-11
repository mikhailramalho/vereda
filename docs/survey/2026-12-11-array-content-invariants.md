# Array-content invariants for k-induction (#1439)

Recorded 2026-12-11. Survey only; no verifier or benchmark changes.

## Result and recommendation

Main proves **83/320 expected-true tasks** in the supplied 440-task list at
30 seconds. Of the other 237, **207 have an inconclusive inductive step**,
**28 refuse the step**, **one stalls in base solving before any step**, and
**one finishes its first base check but produces no step result**.
The content population below is the 207, not all 237 timeouts.

Recommend option (a), initially restricted to store-derived, pointwise prefix
equalities with no cross-iteration dependence. The manually inspected sample
has **3/40 direct targets**, giving a coarse planning estimate of
**207 × 3/40 ≈ 16 additional tasks reached** in this list. Those three are
`array-tiling/poly1.yml`, `array-fpi/indp3.yml`, and
`array-examples/standard_vector_difference_ground.yml`. This is an estimate of
applicable proof obligations, **not 16 measured new proofs within 30 seconds**.
No implementation was made: demonstrated additional successes for every new
option are zero. A shape alone does not establish solver performance or that
all other obligations close. Do not budget all 207 as gains from lambdas.

## Measurement and reproduction

Inputs: the 440 unreach-call tasks of sv-benchmarks' Arrays.set.
Benchmark checkout: `7512b3bc770334ca27c143bcdcc85ca3d15b79da`.
Read each YAML's `unreach-call.prp` entry, expected verdict, `input_files`,
and `options.data_model`; all 440 happen to specify ILP32 (320 true, 120 false).
No expected-false task contributes to an invariant reach estimate.

Both the survey checkout and the requested main binary identify commit
`4efb5fc4bc727758a0f6e8c73dcf082d9fa4fcba`. The executable reports LLVM 23.1.6,
camada 0.27; the logs identify Bitwuzla v0.11.1.
For each YAML, resolve the source and property relative to its directory:

```sh
taskset -c 20-39 gnutimeout -s KILL 30 python3 \
  vereda.py \
  --bin build/vereda \
  --clang <llvm-23>/bin/clang -m32 \
  --property-file /absolute/path/to/properties/unreach-call.prp \
  --incremental-bmc --k-induction /absolute/path/to/input.c
```

A Python `ThreadPoolExecutor(max_workers=20)` launched the commands, inherited
CPUs 20–39, saved combined stdout/stderr per task, and recorded return codes
and wall times. A 900-second KILL limit enclosed the controller; it completed
all tasks. The 30-second limit includes compilation. Every timeout returned
-9 from Python's subprocess API. No other errors or terminal UNKNOWN results
occurred. Build/regression work shared these CPUs during part of the sweep;
these are wall-limit observations under contention, not isolated timings.
No separate memory limit was imposed. This document keeps the counts and the per-task failure inventory.
Automatic counterexample witness output shared the working directory; it was
removed after the run. Verdict classification uses per-task logs and exit
codes, not the shared witness file.

| Expected | SUCCESSFUL | FAILED | 30 s timeout | Total |
|---|---:|---:|---:|---:|
| true | 83 | 0 | 237 | 320 |
| false | 0 | 88 | 32 | 120 |
| total | 83 | 88 | 269 | 440 |

There are no observed wrong proofs or wrong bug reports relative to the YAML
metadata. This does not validate the C definedness of the benchmark suite.

### Expected-true failures

Classification is mutually exclusive. A refusal means the literal
`Inductive step unavailable:` appears; content means an `Inductive step ...
inconclusive` result appears without a refusal. The last two classes have
neither result. There is no refusal/inconclusive overlap in this run.
An inconclusive log is evidence of a failed obligation, not a proof that a
missing array invariant is its sole cause. The 40-source audit below supports
the content interpretation; the remaining 167 were not individually diagnosed
by constructing proofs. Several logs later time out in base solving despite
already having demonstrated an inconclusive step: they stay in the content
class, to avoid counting the same task twice.

| Class | Count | Exact message / evidence |
|---|---:|---|
| content / inconclusive step | 207 | `Inductive step k = ... inconclusive` |
| refused: loop structure | 17 | `unsupported: k-induction needs one unnested loop, entered once` |
| refused: external call | 9 | `unsupported: k-induction with an external call in the loop` |
| refused: pointer-containing object | 2 | `unsupported: a loop transition writing an object that may hold pointers` |
| base too slow before first step | 1 | `array-programs/partial_mod_count_limited_gen.yml`: first base walk takes 3.055 s, then `Solving with Bitwuzla`, with no solve result |
| step phase stalls before result | 1 | `array-industry-pattern/array_of_struct_ptr_mul_init.yml`: first base solve finishes, `Bound 1 too small`, then no step result; the log cannot localize preparation versus walk |

| Family | True proved | Content | Refused | Base slow | Step stalls |
|---|---:|---:|---:|---:|---:|
| array-examples | 35 | 24 | 2 | 0 | 0 |
| array-industry-pattern | 1 | 5 | 4 | 0 | 1 |
| reducercommutativity | 16 | 0 | 6 | 0 | 0 |
| array-tiling | 0 | 27 | 0 | 0 | 0 |
| array-programs | 0 | 13 | 0 | 1 | 0 |
| array-crafted | 14 | 18 | 11 | 0 | 0 |
| array-multidimensional | 15 | 5 | 0 | 0 | 0 |
| array-patterns | 0 | 30 | 0 | 0 | 0 |
| array-cav19 | 0 | 13 | 0 | 0 | 0 |
| array-lopstr16 | 2 | 4 | 5 | 0 | 0 |
| array-fpi | 0 | 68 | 0 | 0 | 0 |

## Shapes: reproducible hand sample of 40

Take the 40 smallest hexadecimal SHA-256 hashes of the UTF-8 string
`1439:` followed by the YAML task path, **among the 207 content tasks only**.
Read their source bodies, assertions, and relevant helper functions. This
avoids selecting only the first directory or favorable examples; hash order
and the complete sample are recorded below. It is a deterministic sample,
not a guarantee of representative family proportions. Extrapolations are
coarse planning numbers with substantial sampling and implementation error.

Use one primary shape per task, chosen to reflect what a complete proof
needs. Shapes overlap mathematically: constant ranges are prefixes with a
constant function, and a closed-form prefix can imply sortedness. A sum task
can also need an initialized-range invariant; it is counted under S so its
extra aggregate obligation is not hidden.

| Code | Primary invariant shape | Sample count | Scaled to 207 (rounded) |
|---|---|---:|---:|
| F | `forall j < i: a[j] == f(j)`; includes polynomial closed forms | 7 | 36 |
| C | `a[j] == c` on a range, possibly guarded by a scalar flag | 2 | 10 |
| S | prefix sums, counts, accumulator relations, or aggregate bounds | 18 | 93 |
| R | relations between arrays (or two struct fields) at corresponding indices | 5 | 26 |
| O | sortedness / neighboring-element order | 1 | 5 |
| P | other content predicates: nonzero, sign, extrema bounds, search/sentinel facts | 7 | 36 |

The extra P category matters: an equality-only candidate family does not
express `forall j < i: a[j] != e`, `a[j] >= max`, or partition sign facts.
The rounded columns are independent and need not sum to 207.

| Task (YAML path) | Shape | Required fact / limit |
|---|---|---|
| `array-crafted/zero_sum_m4.yml` | S | Repeated sum/cancellation over the same nondet array |
| `array-fpi/ss3.yml` | S | sum=N, then aggregate N copies of N |
| `array-cav19/array_tripl_access_init_const.yml` | C | Three interleaved zero writes; footprint caveat below |
| `array-fpi/ms1.yml` | S | All elements zero plus accumulator stays zero |
| `array-examples/standard_seq_init_ground.yml` | O | a[j]=7+j implies neighboring order; recurrence discovery needed |
| `array-programs/partial_mod_count_limited_4.yml` | S | Count zero elements; relate writer k, reader j and lim |
| `array-crafted/zero_sum_m5.yml` | S | Repeated sum/cancellation over the same nondet array |
| `array-examples/standard_sentinel-2.yml` | P | a[pos]=marker and search prefix excludes marker; scalar assertion |
| `array-tiling/rewnifrev.yml` | F | Descending overlapping writes, final a[j]=j; last-write reasoning |
| `array-patterns/array14_pattern.yml` | S | 2-D anti-diagonal count/sum bound after arbitrary updates |
| `array-industry-pattern/array_mul_init.yml` | R | b[j]=a[j] or b[j]=a[j]^2; correlated nondet writes |
| `array-fpi/res2o.yml` | S | Three prefix accumulations, each bounded by N |
| `array-programs/partial_mod_count_limited_3.yml` | S | Count zero elements and preserve writer count limit |
| `array-tiling/pnr2.yml` | P | Two writes per iteration, every written value nonzero |
| `array-examples/standard_vector_difference_ground.yml` | R | c[j]=a[j]-b[j]; direct store-derived target |
| `array-patterns/array7_pattern.yml` | S | Opposite array elements preserved, then total sum zero |
| `array-cav19/array_init_pair_symmetr.yml` | R | a[j]+b[j]=0, hence c[j]=0; correlated writes |
| `array-lopstr16/flag_loopdep_simple.yml` | C | flag=0 implies every scanned field is zero; read-loop invariant |
| `array-fpi/ifcomp.yml` | F | Cubic closed form through three prefix recurrences |
| `array-multidimensional/min-2-u.yml` | P | Minimum bounds every scanned 2-D element |
| `array-lopstr16/motivex.yml` | R | Two ushort fields satisfy disjunction; footprint caveat below |
| `array-examples/standard_partition_original_ground.yml` | P | Compacted positive/negative ranges, two output counters |
| `array-tiling/poly1.yml` | F | a[j]=j*j; direct store-derived target |
| `array-fpi/eqn3.yml` | F | Quadratic closed form through two prefix recurrences |
| `array-crafted/zero_sum_const_m2.yml` | S | Constant contents plus scalar accumulation/cancellation |
| `array-fpi/sqm.yml` | F | a[j]=(j+1)^2 via predecessor recurrence |
| `array-crafted/zero_sum4.yml` | S | Four additions/subtractions of the same symbolic total |
| `array-multidimensional/max-2-u.yml` | P | Maximum bounds every scanned 2-D element |
| `array-crafted/zero_sum_const_m4.yml` | S | Constant contents plus four accumulations/cancellations |
| `array-fpi/s12if.yml` | S | Range changes 1 to 2; accumulate 2*i |
| `array-tiling/nr3.yml` | P | Tiled range satisfies value>=2 or value=0 |
| `array-fpi/brs3.yml` | S | Periodic contents plus bounded prefix sum |
| `array-fpi/ifeqn4.yml` | F | Quadratic closed form with initialization branch |
| `array-tiling/pnr3.yml` | P | Three conditional nonzero writes per iteration |
| `array-fpi/indp3.yml` | F | Successive same-index updates compose to j*j; direct target |
| `array-fpi/sina5.yml` | S | Two totals establish sum=2*N before a[j]=sum+1 |
| `array-fpi/mods.yml` | S | First prove sum=N, then range update and modulo zero |
| `array-crafted/zero_sum_m2.yml` | S | Two complete symbolic totals added then subtracted |
| `array-patterns/array2_pattern.yml` | S | Reversed-index paired updates preserve aggregate zero |
| `array-examples/standard_compareModified_ground.yml` | R | rv implies a-prefix=b-prefix, plus c-prefix=a-prefix |

Two source caveats limit the interpretation of these counts. In
`array_tripl_access_init_const`, an array of length `3*N+1` is written through
`3*N+2`; in `motivex`, the array has 10,000 entries but the loops visit
1,000,000. These are external benchmark sources, left untouched. Counts use
the requested unreach-call metadata, not a claim of defined C behavior or
memory safety. Exclude these two from an initial acceptance-test list.

## Options, cost, and soundness

“Reach” below means an invariant/summary family can address the identified
content obligation. It does not mean a measured ESBMC or CPAchecker result.
Neither competing verifier was run, and no Vereda experiment was retained.
The numerical estimates all use the same 207-task population and sample.

### (a) Checked written-range candidates represented with lambdas

Propose from each store a candidate such as
`forall j: lo <= j && j < i => a[j] == f(j)`.
The RHS may read a stable input array (`c[j]=a[j]-b[j]`), use the index, or
compose a same-index update with an already established preceding range.
Check initiation on entry and preservation at an arbitrary iteration, just
like the scalar candidates; share only established facts across sequential
loops. On loop exit instantiate the range at the reader's symbolic index.

The existing machinery is in [analysis/loops.h](../../src/analysis/loops.h),
[memory/memory.cpp](../../src/memory/memory.cpp), and
[encode/terms.h](../../src/encode/terms.h). `Terms::lambda` is a definitional
array with lazy select reduction, **not a general forall assertion API**.
For an oriented equality with independent RHS, represent havoced memory as
`lambda j. ite(in_written_range(j), f(j), fresh_suffix[j])`.
Checking preservation needs an arbitrary violating index, not only the
current store index. Checking a candidate against actual entry/exit memory
also needs an entailment obligation; simply replacing memory by the candidate
would assume the conclusion. One fresh index assumed equal to f(index) is
not a universal hypothesis. General relational/inequality hypotheses require
additional sound instantiation or quantified solver support beyond this
simple definitional encoding.

The first implementation should cover exactly the three direct sample
targets named above: F's `poly1`, F's `indp3`, and R's `vector_difference`.
That is **3/40, approximately 16/207** reached. A broader family encompassing
all F+C+R shapes has an expressiveness ceiling of **14/40, approximately
72/207**; this is not the first implementation's expected yield. It requires
polynomial recurrence discovery (e.g. `ifcomp`), correlated nondet/field
relations, guarded facts from read loops, descending/multiple writes, and
suitable handling of the two benchmark footprint caveats. None follows just
from calling `Terms::lambda`. S's 18/40 and P's 7/40 remain separate work.
O's 1/40 can instead use the stronger formula a[j]=7+j, but generating that
recurrence is also outside the proposed narrow start.

Cost: moderate new candidate analysis and memory binding; solver terms scale
with observed symbolic selects rather than enumerating N elements. Nonlinear
RHSs can still be expensive. Soundness requires correct byte/element widths,
object identity and aliasing, untouched suffix/frame preservation, conditional
stores, independent nondet values per iteration, no index wrap or accidental
signed/unsigned range change, and rejection when the store depends on a
previous element without a justified closed form. Candidate removal must
invalidate every dependent held step. Base checks remain mandatory; a
counterexample to a candidate causes its rejection, not an UNSAFE verdict.

### (b) ESBMC: k-induction and exact array loop summaries

The read paper is **“Handling loops in bounded model checking of C programs
via k-induction”**, Mikhail Y. R. Gadelha, Hussama I. Ismail and Lucas C.
Cordeiro, International Journal on Software Tools for Technology Transfer
19(1):97–114, 2017 (online 2015),
[DOI 10.1007/s10009-015-0407-9](https://doi.org/10.1007/s10009-015-0407-9).
Its proof-rule, CPAchecker comparison and related-work sections were read. It separates base, forward-condition and inductive-step
checks: havoc loop variables, assume preceding property instances, check the
next one; a base check through the successful step bound is necessary.
Plain k-induction does not invent a universally quantified array-content
invariant. Porting that rule alone gives **0/40 newly addressed content shapes**.

Also read ESBMC's **“Verification Algorithms”** and **“Usage”** documentation
(undated pages; local documentation revision
`192e484853e6bb4abb307d14a8d987e4496f5926`, dated 2026-12-08):
[proof rule](https://github.com/esbmc/esbmc/blob/192e484853e6bb4abb307d14a8d987e4496f5926/website/content/docs/theory/verification-algorithms.md)
and [Summarising array loops](https://github.com/esbmc/esbmc/blob/192e484853e6bb4abb307d14a8d987e4496f5926/website/content/docs/usage.md).
The current docs describe interval, points-to and finite
reachable-state strengthening; none supplies arbitrary prefix sums.

The array-summary technique runs a representative nondet iteration to keep
body checks, then assigns a lambda for the complete written range. It is an
exact loop transformation, not a guessed invariant. The inspected local
`src/goto-programs/goto_array_loop_summary.cpp` constructs
`array_lambda2tc`, preserving pre-loop contents outside the range. Its matcher
requires one direct array-element write, ascending counting, and no reads
of other elements of the written array. Nondet values use a fresh array.
This handles pointwise F/C and direct copy/map R, not arbitrary aggregates,
sortedness, or loop-carried recurrences. An accumulator whose increment reads
a modified loop index/array is not a constant-delta induction variable.

At the source-shape level, **1/40** sampled complete writer patterns directly
matches that restricted array-write technique: `standard_vector_difference_ground`
(the relevant c-writing loop; its input-fill loop need not have a relation).
That is approximately **5/207** potential targets, not a prediction of the
ESBMC pipeline's results. `poly1` and `indp3` use malloc-rooted arrays, beyond
the inspected direct-array matcher. Extending summaries to those pointer
roots and carrying their effects through induction's sequential transitions
would reach the same **3/40 (~16)** narrow targets as (a).
Vereda already summarizes such loops in its base walk: `poly1` logs
`Summarised 1 array loop(s)` but still has an inconclusive step. Reusing the
existing base summary alone therefore has **zero demonstrated incremental
wins**; the missing connection to the step still needs work, as #1351 found.

Cost: low for reusing a recognized exact summary, moderate/high to extend its
matcher and alias/frame reasoning. Soundness depends on iteration independence,
exact trip count, no missed exits/checks, correct store overlap/order and
per-iteration nondet. It must not summarize a reduction as independent stores.

### (c) CPAchecker: invariant generation alongside k-induction

The 2017 paper read above, in its comparison and related-work sections,
reports CPAchecker's k-induction with continuously refined invariants and
explains feeding generated invariant candidates to the step. This is a
**secondary source**, not a reading of the CPAchecker implementation or its
original invariant-generation paper. No primary CPAchecker array-abstraction
paper or docs were available in the local material located, and network
access is unavailable. Consequently this survey does not attribute a specific
array abstraction, template language, or current array-solving count to
CPAchecker. The paper it references was not read and is not cited here as if
it had been.

The applicable design choice is to separate invariant discovery from the
proof engine, refine candidate strength, and feed only justified invariants
to induction. Scalar range discovery alone addresses **0/40** of the missing
content shapes. Coupled with (a)'s initial array templates it targets the same
**3/40 (~16/207)**, not an additional disjoint set. A hypothetical generator
for all sampled shapes could express **40/40**, but that is only an upper
bound requiring aggregates, relational predicates, nested-index facts and
recurrence synthesis; it is not a supported CPAchecker reach estimate.
CPAchecker's actual reach on these 207 tasks is **unmeasured/unknown**.

Cost: high for a new abstraction/refinement infrastructure; a candidate
producer can be cheaper when attached to the existing checker. Soundness
requires an over-approximation of all reachable states or checked initiation
and consecution; a refined abstraction cannot assume a sampled index stands
for all array elements without a sound abstraction theorem. Infinite-state
integer invariants also need reconciliation with Vereda's finite-width C
arithmetic. Changing the discovery schedule alone repairs no array fact.

### (d) Simpler alternatives

Fully execute loops with a statically justified small maximum, keeping the
unwinding-completeness check. This needs no new invariant language, can cover
any shape for those finite executions, and costs proportional to trip count
(and paths/solver difficulty). Among the **40 sampled tasks, zero have all
relevant loops bounded by a small constant of at most 256**: the fixed bounds
are at least 1,000 or the bounds are symbolic. Thus **0/40, estimated zero
additional targets in this sample-based plan**; no claim is made that no
unsampled task has a useful small bound. A known small nested tile, such as
`nr3`'s inner loop of length 3, does not eliminate its symbolic outer loop.
A fixed execution budget or a timeout is not a completeness proof.

For S, consider a later, smaller step than a general sum theory: after proving
constant/periodic contents, propose scalar closed forms for the accumulator
and check them. `ms1` needs sum=0; `brs3` can use a linear upper bound;
`res2o` needs totals bounded by 3*N. This reaches a subset of S's **18/40
(~93/207) ceiling**, not all of it: repeated sums of an arbitrary unchanged
array (`zero_sum*`) need a shared aggregate/snapshot relation, while
`array14_pattern` needs a 2-D count bound. This survey does not assign a
fabricated exact count to a scalar-template family that has not been defined.
Narrow (a) is the recommended first step because it reuses the current
representation, has three explicit acceptance targets, and avoids committing
to a general quantified or aggregate engine before measuring those targets.

## Validation and limits

No verifier code changed and the vereda suite passes. The counts are wall-limit
observations on a shared machine, not isolated timings.

## Expected-true failure inventory

C = content/inconclusive; L = refused loop structure; E = refused external
call; H = refused pointer-containing object; B = base slow; T = step stalls.


| Task | Class | Task | Class |
|---|---|---|---|
| `array-examples/data_structures_set_multi_proc_ground-2.yml` | H | `array-examples/relax-2-2.yml` | C |
| `array-examples/sanfoundry_02_ground.yml` | C | `array-examples/sanfoundry_10_ground.yml` | C |
| `array-examples/sanfoundry_27_ground.yml` | C | `array-examples/sanfoundry_43_ground.yml` | H |
| `array-examples/sorting_bubblesort_ground-1.yml` | C | `array-examples/sorting_selectionsort_ground-2.yml` | C |
| `array-examples/standard_compareModified_ground.yml` | C | `array-examples/standard_compare_ground.yml` | C |
| `array-examples/standard_find_ground-1.yml` | C | `array-examples/standard_maxInArray_ground.yml` | C |
| `array-examples/standard_minInArray_ground-2.yml` | C | `array-examples/standard_palindrome_ground.yml` | C |
| `array-examples/standard_partial_init_ground.yml` | C | `array-examples/standard_partition_ground-2.yml` | C |
| `array-examples/standard_partition_original_ground.yml` | C | `array-examples/standard_password_ground.yml` | C |
| `array-examples/standard_running-2.yml` | C | `array-examples/standard_sentinel-2.yml` | C |
| `array-examples/standard_sentinel.i.v+cfa-reducer.yml` | C | `array-examples/standard_seq_init_ground.yml` | C |
| `array-examples/standard_strcpy_ground-1.yml` | C | `array-examples/standard_strcpy_original-2.yml` | C |
| `array-examples/standard_vararg_ground.yml` | C | `array-examples/standard_vector_difference_ground.yml` | C |
| `array-industry-pattern/array_monotonic.yml` | C | `array-industry-pattern/array_mul_init.yml` | C |
| `array-industry-pattern/array_of_struct_break.yml` | C | `array-industry-pattern/array_of_struct_ptr_cond_init.yml` | E |
| `array-industry-pattern/array_of_struct_ptr_monotonic.yml` | E | `array-industry-pattern/array_of_struct_ptr_mul_init.yml` | T |
| `array-industry-pattern/array_of_struct_single_elem_init.yml` | C | `array-industry-pattern/array_ptr_partial_init.yml` | E |
| `array-industry-pattern/array_ptr_single_elem_init-1.yml` | E | `array-industry-pattern/array_shadowinit.yml` | C |
| `reducercommutativity/max.yml` | L | `reducercommutativity/max10-1.yml` | L |
| `reducercommutativity/max20-1.yml` | L | `reducercommutativity/max40-1.yml` | L |
| `reducercommutativity/max60-2.yml` | L | `reducercommutativity/sep.yml` | L |
| `array-tiling/mbpr2.yml` | C | `array-tiling/mbpr3.yml` | C |
| `array-tiling/mbpr4.yml` | C | `array-tiling/mbpr5.yml` | C |
| `array-tiling/mlceu2.yml` | C | `array-tiling/nr2.yml` | C |
| `array-tiling/nr3.yml` | C | `array-tiling/nr4.yml` | C |
| `array-tiling/nr5.yml` | C | `array-tiling/pnr2.yml` | C |
| `array-tiling/pnr3.yml` | C | `array-tiling/pnr4.yml` | C |
| `array-tiling/pnr5.yml` | C | `array-tiling/poly1.yml` | C |
| `array-tiling/poly2.yml` | C | `array-tiling/pr2.yml` | C |
| `array-tiling/pr3.yml` | C | `array-tiling/pr4.yml` | C |
| `array-tiling/pr5.yml` | C | `array-tiling/revcpyswp2.yml` | C |
| `array-tiling/rew.yml` | C | `array-tiling/rewnif.yml` | C |
| `array-tiling/rewnifrev.yml` | C | `array-tiling/rewnifrev2.yml` | C |
| `array-tiling/rewrev.yml` | C | `array-tiling/skipped.yml` | C |
| `array-tiling/tcpy.yml` | C | `array-programs/copysome1-1.yml` | C |
| `array-programs/copysome2-1.yml` | C | `array-programs/partial_mod_count_1.yml` | C |
| `array-programs/partial_mod_count_2.yml` | C | `array-programs/partial_mod_count_3.yml` | C |
| `array-programs/partial_mod_count_4.yml` | C | `array-programs/partial_mod_count_5.yml` | C |
| `array-programs/partial_mod_count_limited_1.yml` | C | `array-programs/partial_mod_count_limited_2.yml` | C |
| `array-programs/partial_mod_count_limited_3.yml` | C | `array-programs/partial_mod_count_limited_4.yml` | C |
| `array-programs/partial_mod_count_limited_5.yml` | C | `array-programs/partial_mod_count_limited_base.yml` | C |
| `array-programs/partial_mod_count_limited_gen.yml` | B | `array-crafted/bAnd4.yml` | L |
| `array-crafted/bAnd5.yml` | L | `array-crafted/bor4.yml` | L |
| `array-crafted/bor5.yml` | L | `array-crafted/mapavg4.yml` | L |
| `array-crafted/mapavg5.yml` | L | `array-crafted/mapsum4.yml` | L |
| `array-crafted/mapsum5.yml` | L | `array-crafted/xor3.yml` | L |
| `array-crafted/xor4.yml` | L | `array-crafted/xor5.yml` | L |
| `array-crafted/zero_sum1.yml` | C | `array-crafted/zero_sum2.yml` | C |
| `array-crafted/zero_sum3.yml` | C | `array-crafted/zero_sum4.yml` | C |
| `array-crafted/zero_sum5.yml` | C | `array-crafted/zero_sum_const1.yml` | C |
| `array-crafted/zero_sum_const2.yml` | C | `array-crafted/zero_sum_const3.yml` | C |
| `array-crafted/zero_sum_const4.yml` | C | `array-crafted/zero_sum_const5.yml` | C |
| `array-crafted/zero_sum_const_m2.yml` | C | `array-crafted/zero_sum_const_m3.yml` | C |
| `array-crafted/zero_sum_const_m4.yml` | C | `array-crafted/zero_sum_const_m5.yml` | C |
| `array-crafted/zero_sum_m2.yml` | C | `array-crafted/zero_sum_m3.yml` | C |
| `array-crafted/zero_sum_m4.yml` | C | `array-crafted/zero_sum_m5.yml` | C |
| `array-multidimensional/add-2-n-u.yml` | C | `array-multidimensional/diff-2-n-u.yml` | C |
| `array-multidimensional/init-non-constant-2-n-u.yml` | C | `array-multidimensional/max-2-u.yml` | C |
| `array-multidimensional/min-2-u.yml` | C | `array-patterns/array10_pattern.yml` | C |
| `array-patterns/array11_pattern.yml` | C | `array-patterns/array12_pattern.yml` | C |
| `array-patterns/array13_pattern.yml` | C | `array-patterns/array14_pattern.yml` | C |
| `array-patterns/array15_pattern.yml` | C | `array-patterns/array16_pattern.yml` | C |
| `array-patterns/array17_pattern.yml` | C | `array-patterns/array18_pattern.yml` | C |
| `array-patterns/array19_pattern.yml` | C | `array-patterns/array1_pattern.yml` | C |
| `array-patterns/array20_pattern.yml` | C | `array-patterns/array21_pattern.yml` | C |
| `array-patterns/array22_pattern.yml` | C | `array-patterns/array23_pattern.yml` | C |
| `array-patterns/array24_pattern.yml` | C | `array-patterns/array25_pattern.yml` | C |
| `array-patterns/array26_pattern.yml` | C | `array-patterns/array27_pattern.yml` | C |
| `array-patterns/array28_pattern.yml` | C | `array-patterns/array29_pattern.yml` | C |
| `array-patterns/array2_pattern.yml` | C | `array-patterns/array30_pattern.yml` | C |
| `array-patterns/array3_pattern.yml` | C | `array-patterns/array4_pattern.yml` | C |
| `array-patterns/array5_pattern.yml` | C | `array-patterns/array6_pattern.yml` | C |
| `array-patterns/array7_pattern.yml` | C | `array-patterns/array8_pattern.yml` | C |
| `array-patterns/array9_pattern.yml` | C | `array-cav19/array_doub_access_init_const.yml` | C |
| `array-cav19/array_init_both_ends_multiple_sum.yml` | C | `array-cav19/array_init_nondet_vars.yml` | C |
| `array-cav19/array_init_pair_sum_const.yml` | C | `array-cav19/array_init_pair_symmetr.yml` | C |
| `array-cav19/array_init_pair_symmetr2.yml` | C | `array-cav19/array_init_var_plus_ind.yml` | C |
| `array-cav19/array_init_var_plus_ind2.yml` | C | `array-cav19/array_init_var_plus_ind3.yml` | C |
| `array-cav19/array_min_and_copy_shift_sum_add.yml` | C | `array-cav19/array_tiling_poly6.yml` | C |
| `array-cav19/array_tiling_tcpy.yml` | C | `array-cav19/array_tripl_access_init_const.yml` | C |
| `array-lopstr16/base_case.yml` | E | `array-lopstr16/break-1.yml` | E |
| `array-lopstr16/break-2.yml` | C | `array-lopstr16/flag_loopdep.yml` | E |
| `array-lopstr16/flag_loopdep_simple.yml` | C | `array-lopstr16/motivex.yml` | C |
| `array-lopstr16/partial_lesser_bound.yml` | E | `array-lopstr16/single_elem_safe.yml` | E |
| `array-lopstr16/sum_multi_array.yml` | C | `array-fpi/brs1.yml` | C |
| `array-fpi/brs2.yml` | C | `array-fpi/brs3.yml` | C |
| `array-fpi/brs4.yml` | C | `array-fpi/brs5.yml` | C |
| `array-fpi/conda.yml` | C | `array-fpi/condg.yml` | C |
| `array-fpi/condm.yml` | C | `array-fpi/condn.yml` | C |
| `array-fpi/eqn1.yml` | C | `array-fpi/eqn2.yml` | C |
| `array-fpi/eqn3.yml` | C | `array-fpi/eqn4.yml` | C |
| `array-fpi/eqn5.yml` | C | `array-fpi/ifcomp.yml` | C |
| `array-fpi/ifeqn1.yml` | C | `array-fpi/ifeqn2.yml` | C |
| `array-fpi/ifeqn3.yml` | C | `array-fpi/ifeqn4.yml` | C |
| `array-fpi/ifeqn5.yml` | C | `array-fpi/ifncomp.yml` | C |
| `array-fpi/indp2.yml` | C | `array-fpi/indp3.yml` | C |
| `array-fpi/indp4.yml` | C | `array-fpi/indp5.yml` | C |
| `array-fpi/modn.yml` | C | `array-fpi/modp.yml` | C |
| `array-fpi/mods.yml` | C | `array-fpi/ms1.yml` | C |
| `array-fpi/ms2.yml` | C | `array-fpi/ms3.yml` | C |
| `array-fpi/ms4.yml` | C | `array-fpi/ms5.yml` | C |
| `array-fpi/ncomp.yml` | C | `array-fpi/nsqm-if.yml` | C |
| `array-fpi/nsqm.yml` | C | `array-fpi/pcomp.yml` | C |
| `array-fpi/res1.yml` | C | `array-fpi/res1o.yml` | C |
| `array-fpi/res2.yml` | C | `array-fpi/res2o.yml` | C |
| `array-fpi/s12if.yml` | C | `array-fpi/s1if.yml` | C |
| `array-fpi/s1lif.yml` | C | `array-fpi/s22if.yml` | C |
| `array-fpi/s2if.yml` | C | `array-fpi/s2lif.yml` | C |
| `array-fpi/s32if.yml` | C | `array-fpi/s3if.yml` | C |
| `array-fpi/s3lif.yml` | C | `array-fpi/s42if.yml` | C |
| `array-fpi/s4if.yml` | C | `array-fpi/s4lif.yml` | C |
| `array-fpi/s52if.yml` | C | `array-fpi/s5if.yml` | C |
| `array-fpi/s5lif.yml` | C | `array-fpi/sina1.yml` | C |
| `array-fpi/sina2.yml` | C | `array-fpi/sina3.yml` | C |
| `array-fpi/sina4.yml` | C | `array-fpi/sina5.yml` | C |
| `array-fpi/sqm-if.yml` | C | `array-fpi/sqm.yml` | C |
| `array-fpi/ss1.yml` | C | `array-fpi/ss2.yml` | C |
| `array-fpi/ss3.yml` | C | `array-fpi/ss4.yml` | C |
| `array-fpi/ssina.yml` | C |  |  |

Follow-up issues: #1439 stays open to implement and measure written-range candidates; #1351 tracks keeping a preceding loop's array contents.

# What limits induction on callee loops with several entries?

Issues #1207 and #1134 ask why k-induction refuses callee loops that are
entered from several call sites. An 8-line exception that expanded calls
reaching `reach_error` directly left the prepared IR unchanged on all 60
sampled inputs, so it was reverted. This survey gives the cause of each
remaining timeout.

## Sample

The sample is 60 of the 66 earlier #1441 refusal candidates with an
unreach-call property: tasks whose first step diagnostic said `one unnested`,
drawn with `random.Random(1207).sample` from their sorted YAML paths. The old
records cover other properties too, so the sample measures how often the
diagnostic recurs in this pool.

On sv-benchmarks 7512b3bc770, 24 of the 60 tasks still gave `k-induction needs
one unnested loop, entered once` at `-m32` with `--incremental-bmc
--k-induction`. LoopInfo and the reachable calls in the prepared IR put all 24
in one category: the loop's function is called from several sites outside any
loop. Fifteen array-crafted tasks and four reducercommutativity tasks call a
reduction three times. Four seq-pthread programs have three dispatch sites for
each of two thread functions. In trex01-2 the two sites are on opposite
branches. No refusal came from a call inside a loop, from nested loops in
sequence, or from recursion.

| Earlier 60-second measurements | TRUE | FALSE | Timeout |
| --- | ---: | ---: | ---: |
| 60 candidates, first run | 37 | 7 | 16 |
| Same 60, second run | 38 | 7 | 15 |
| 24 original matches, first run | 15 | 0 | 9 |
| Same 24, second run | 16 | 0 | 8 |

Every conclusive result agreed with the YAML property. bAnd4 and trex01-2
became TRUE in the second run, while mapavg4 timed out.

## Main at 120 seconds

The cohort is the nine tasks that both refused and timed out in the first run,
plus mapavg4. Each ran on main at 342214651 with its unreach-call property,
`-m32 --incremental-bmc --k-induction` and a 120-second limit, compilation
included. The step diagnostics and base checks below come from the same runs as
the verdicts.

Four tasks proved TRUE and six timed out. Only trex01-2 sent an inductive query
to the solver. All six timeouts happened in base solving. A time marked "at
least" runs from the last base solver entry to the deadline; it leaves out
compilation, walking and earlier queries.

| Task | Result at 120 s | What happened |
| --- | --- | --- |
| array-crafted/bAnd4 | TRUE, 53.3 s | Constant-trip callee stayed separate. At k=100001 the final base walk took 7.1 s and solving took 42.7 s to show the three bitwise AND results equal. |
| array-crafted/bor4 | TRUE, 90.8 s | Same refusal for bitwise OR. At k=100001 the final walk took 14.8 s and solving took 67.2 s. |
| array-crafted/mapavg4 | TRUE, 29.0 s | Same refusal. The full base case at k=100001 took 6.8 s to walk and 17.5 s to solve. The earlier timeout did not recur. |
| reducercommutativity/max40-1 | Timeout | Same refusal. The base reached its final bound of 41 and started solving at 0.16 s. At least 119.8 s went into that solve. |
| reducercommutativity/max60-2 | Timeout | Same refusal for 60 elements. At k=61 solving started at 0.18 s and took at least 119.8 s. |
| seq-pthread/cs_lamport | Timeout | Thread call sites kept separate. Step construction refused the pointer initializer. The base solver at k=5 ran for at least 117.7 s. |
| seq-pthread/cs_szymanski | Timeout | Same construction refusal. The base reached k=17. It spent 14.9 s solving k=15 and at least 18.7 s solving k=17. |
| seq-pthread/cs_dekker | Timeout | Same construction refusal. Base solving took 29.7 s at k=7 and 27.8 s at k=9. At least 44.0 s went into the unfinished k=11 solve. |
| seq-pthread/cs_dekker_unfair | Timeout | Same construction refusal. The k=11 base solve started at 66.2 s and took at least 53.7 s. |
| loops/trex01-2 | TRUE, 0.18 s | The two calls to f outside loops each got copies of both loops. All four steps held at k=1, with 0.002–0.007 s solving per step. The candidates for each copy included a positive interval for z. |

## Fixed-trip reductions

Five of the ten tasks call a fixed-trip reduction before a swap, after the swap
and after a rotation. #1475 leaves these calls intact on purpose. The verifier
gives the entered-once diagnostic before sending a step query. The index ranges
do not express the needed relation between the return values across the three
array states. Earlier runs that forced expansion also found that separately
havocked accumulators lose that relation; see
[constant-call base proofs](2026-12-11-constant-call-base-proofs.md).

In both maximum tasks the input is arbitrary, each reduction starts at zero,
and the final check compares three signed maxima. With only 40 or 60 elements,
the full base walk takes under a tenth of a second at its final bound. The cost
lies in deciding that reductions in different orders are equal. An encoding
aware of reductions could put signed maximum over the same multiset of
bit-vector leaves, the initial zero included, into one canonical form. A
higher-level summary would instead need to show that the stores permute exactly
the range each call reads. That could also cover AND, OR and modular sums, if
the summary keeps element widths, extensions, index contributions, division
and every intermediate property check. Neither is the same work as separating
the headers.

## Pointer writes in the sequentialized protocols

Four of the six timeouts share the same first obstacle. Each of the three
dispatch sites has its own copy of the thread loops. All four refused the write
at `main/for.cond` to the automatic array `__CS_cp___CS_thread_lockedon`. The
initializer writes nine independently chosen integer-to-pointer values into a
3-by-3 array. The program later copies pointer values into the round state and
compares them in its consistency assumptions. The existing scalar transition
cannot supply the pointer provenance those reads need.

To isolate this refusal, a copy of each C input expanded just the two fixed
initializer loops into their nine iterations, keeping the order and number of
nondeterministic calls, stores and final counter values. All four then reached
a k=1 step, and each step was inconclusive on the final
`__VERIFIER_assert(__CS_error != 1)`. The proposed ranges only established
`__CS_ret == 0` at the candidate headers; the failed obligation was the
reachability property itself. Neither a rejected interval candidate nor a slow
step solve explains these four results.

| Expanded initializer | First inconclusive header | Step solve |
| --- | --- | ---: |
| cs_dekker | while.cond.i273 | 1.74 s |
| cs_dekker_unfair | while.cond.i273 | 1.97 s |
| cs_lamport | while.body.i445 | 4.43 s |
| cs_szymanski | while.cond120.i400 | 1.48 s |

## Decision

The common open case needs two proofs. First, the step must cover every
possible initialized pointer value. One option runs a prefix whose trip counts
are proved finite exactly, keeping all checks and the original order of
effects. A pointer-aware transition could instead summarize the writes, but it
would have to cover the possible object identities, offsets, untouched slots
and aliases. The expanded-initializer runs show how far even exact
initialization gets on these programs.

Second, an abstract loop exit must keep enough scheduler and protocol state to
rule out the error flag on runs that pass the consistency checks between
rounds. The `__CS_ret` range alone does not. A proof could carry checked
relations between the shared protocol variables and thread states at the loop
headers, or keep more of their joint transition through the dispatches. No
invariant known to suffice for all four has been checked. Removing the pointer
refusal alone would give neither proof, so this survey stops at the design
choice.

Follow-up issues: #1616.

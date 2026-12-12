# Checked affine relations between global cells (#1580)

The original design and measurements describe `0ff630408`; the benchmark-box
follow-up below records the subsequent uncommitted performance fix.

The pump needs a relation between water and the running flag, rather than
another scalar threshold. The existing candidate representation and consumer
already express and check `waterLevel - 2*pumpRunning in [0,3)`. This change
adds a finite producer; it does not assert an unproved abstract-analysis fact.
The design context is the combinations/product-lines survey accompanying
#1384 and the constant-trip combinations survey.

## Proposal family and cost bound

The new family is proposed only on the existing retry after an inconclusive
inductive step. A loop already proved by scalar/recurrence claims pays no
new relational obligations. The retry performs the ordinary fresh checks of
entry and preservation before any new claim can support a verdict. This is
a structural proof-result choice, with no elapsed-time or task-name switch.

A cell must be a mutable integer global used only by simple whole-cell loads
and stores, with at least one reachable store. Its initializer, literal stores,
and direct load comparisons supply a signed-sorted constant vocabulary.
Cells with more than eight distinct constants are omitted as a whole.
For each reachable defined function, collect cells written by it and its
reachable direct callees. Writers with more than eight eligible cells are
omitted as a whole. Each remaining writer selects ordered same-width pairs.
Pair identities are deduplicated across writers, not multiplied by call sites.

For a selected pair `(x,y)` and each nonzero constant `c` belonging to `x`,
propose `x + c*y` and `x - c*y` in `[min(constants(x)), max(constants(x))+1)`.
Skip a vocabulary whose maximum is the signed maximum, avoiding endpoint
wraparound. Operations and coefficients retain the original machine width.
The consumer still interprets the sum with wrapping bitvector arithmetic.
There are no guessed pump-specific coefficients, elapsed-time switches,
or changes to the proof or counterexample obligations.

Private global cells can become header phis during IR preparation, as both
pump reductions do. Apply the same templates to same-width header phis with
finite scalar-range proposals. Their literal incoming assignments and
comparisons supply constants; arithmetic increments and decrements supply
no range endpoint. Traversal follows incoming phis, selects and arithmetic
operands with a visited set. The scalar ranges select operands only; they
are still checked claims. At most eight eligible phis are paired at a header.
Mixed global/phi pairs are admitted only when the combined eligible cell and
phi count is at most eight. Unbounded arithmetic counters are omitted even
when their incoming expressions contain literal deltas, avoiding costly
refuted claims that duplicate the recurrence and difference producers.

Let F be the number of reachable defined functions and H the total number
of their loop headers. There are at most 56F directed global pairs and
16 templates per pair per header. Phi and mixed templates together add at
most 896 per header. Thus the raw new family is bounded by
`896*(F+1)*H`, independently of the square of the module's global count.
Existing normalized candidate deduplication can reduce this bound further.
The syntactic limits affect completeness and cost only. Large functions,
escaped cells, different integer widths and vocabularies beyond the limits
may receive no new relation.

The reachable base case checks every candidate at loop entry and visits;
the inductive step checks preservation and retires refuted candidates through
the existing mechanism. No new assumption is inserted into the base case.
The false pump twin now also requires a dropped-candidate diagnostic.

## Measurements

The before column is main at `bd20445e`; after is this change on main at
`bf765fcc`. SV-Benchmarks is
`7512b3bc770334ca27c143bcdcc85ca3d15b79da`. Hardware is an Intel Xeon E5-2698 v4
at 2.20 GHz, with LLVM/clang 23.1.6, camada 0.27 and Bitwuzla 0.11.1.
Each benchmark has
`gnutimeout -s KILL 60`, including front-end compilation and all verification.
All benchmarks use ILP32, the unreach-call property, incremental BMC and
k-induction. These are single observations on a loaded machine; the
benchmark-box numbers below are the ones to rely on.

The minepump list is the ten tasks identified by the #1384 survey. The ECA
sample is `Problem01_label00` through `Problem19_label00`, plus
`Problem19_label01`, selected before measuring the distributed sample.
Generated `aN` state-global declarations range from four to thirty across
the sample; Problems 03, 06 and 09 each have thirty, besides support cells. An initial Problem01-only
pilot was replaced by this distributed sample and is excluded below.

Default ECA runs retain explicit-state search. A separate candidate control
uses the same twenty tasks with `--explicit-state-search=false --max-k-step 1`.
This exposes candidate cost even where the default shortcut returns first.
Its bounded UNKNOWN answers are not counted as performance regressions
against unbounded default runs. Both before and after use identical control
flags. `C` is the number of candidate proposal log entries across the run,
including the optional retry and normalized deduplication within each family.
It counts proposals, not the number retained after refutation; a zero may
mean explicit search returns or times out before proposing candidates. Times are wall
seconds, and TIMEOUTs are censored at sixty seconds.

S/F/U/T mean SUCCESSFUL/FAILED/UNKNOWN/TIMEOUT. C counts all emitted proposals.

### Ten minepumps

| Task | Expected | Before: verdict seconds / C | After: verdict seconds / C | After dropped |
|---|---|---|---|---:|
| `minepump_spec1_product57.cil` | true | T 60.015 / 4 | S 0.232 / 16 | 9 |
| `minepump_spec1_product58.cil` | true | T 60.008 / 4 | S 0.285 / 27 | 16 |
| `minepump_spec1_product59.cil` | true | T 60.023 / 4 | S 0.292 / 27 | 18 |
| `minepump_spec1_product60.cil` | true | T 60.008 / 4 | S 0.284 / 27 | 19 |
| `minepump_spec2_product49.cil` | true | T 60.008 / 5 | S 0.292 / 28 | 18 |
| `minepump_spec2_product50.cil` | true | T 60.012 / 5 | S 0.359 / 42 | 27 |
| `minepump_spec2_product51.cil` | true | T 60.006 / 5 | S 0.356 / 42 | 29 |
| `minepump_spec2_product52.cil` | true | T 60.007 / 5 | S 0.363 / 42 | 30 |
| `minepump_spec2_product57.cil` | true | T 60.012 / 5 | S 0.313 / 28 | 13 |
| `minepump_spec2_product58.cil` | true | T 60.009 / 5 | S 0.386 / 42 | 21 |

All ten after runs prove at k=1. The candidate family is proposed once;
refuted claims are retired. No pump continues through hundreds of bounds.

### Twenty ECA tasks, default shortcut retained

| Task | Expected | Before: verdict seconds / C | After: verdict seconds / C |
|---|---|---|---|
| `Problem01_label00` | true | S 0.196 / 0 | S 0.191 / 0 |
| `Problem02_label00` | true | S 0.209 / 0 | S 0.186 / 0 |
| `Problem03_label00` | true | S 0.335 / 0 | S 0.320 / 0 |
| `Problem04_label00` | true | S 1.237 / 0 | S 1.201 / 0 |
| `Problem05_label00` | false | T 60.003 / 9 | T 60.006 / 236 |
| `Problem06_label00` | false | T 60.004 / 31 | T 60.008 / 31 |
| `Problem07_label00` | true | T 60.006 / 0 | T 60.009 / 0 |
| `Problem08_label00` | true | T 60.006 / 0 | T 60.005 / 0 |
| `Problem09_label00` | true | T 60.006 / 0 | T 60.004 / 0 |
| `Problem10_label00` | true | S 4.298 / 5 | S 1.173 / 5 |
| `Problem11_label00` | false | T 60.009 / 5 | T 60.005 / 173 |
| `Problem12_label00` | false | T 60.004 / 4 | T 60.008 / 4 |
| `Problem13_label00` | true | T 60.012 / 5 | T 60.006 / 5 |
| `Problem14_label00` | true | S 3.203 / 4 | S 1.809 / 4 |
| `Problem15_label00` | false | T 60.008 / 3 | T 60.003 / 3 |
| `Problem16_label00` | false | T 60.005 / 4 | T 60.014 / 4 |
| `Problem17_label00` | true | T 60.013 / 3 | T 60.008 / 3 |
| `Problem18_label00` | false | T 60.006 / 4 | T 60.010 / 164 |
| `Problem19_label00` | true | T 60.008 / 3 | T 60.004 / 3 |
| `Problem19_label01` | true | T 60.007 / 3 | T 60.003 / 3 |

### The same ECA tasks, candidate control through k=1

| Task | Expected | Before: verdict seconds / C | After: verdict seconds / C |
|---|---|---|---|
| `Problem01_label00` | true | S 0.618 / 8 | S 1.285 / 8 |
| `Problem02_label00` | true | S 0.571 / 7 | S 1.159 / 7 |
| `Problem03_label00` | true | U 3.777 / 31 | U 6.000 / 31 |
| `Problem04_label00` | true | S 5.598 / 9 | S 11.044 / 9 |
| `Problem05_label00` | false | U 20.040 / 9 | T 60.004 / 236 |
| `Problem06_label00` | false | T 60.004 / 31 | U 49.711 / 31 |
| `Problem07_label00` | true | U 28.034 / 12 | U 15.661 / 12 |
| `Problem08_label00` | true | U 49.516 / 12 | U 32.106 / 12 |
| `Problem09_label00` | true | T 60.005 / 31 | U 34.353 / 31 |
| `Problem10_label00` | true | S 1.948 / 5 | S 1.418 / 5 |
| `Problem11_label00` | false | U 20.754 / 5 | T 60.003 / 173 |
| `Problem12_label00` | false | T 60.005 / 4 | T 60.004 / 4 |
| `Problem13_label00` | true | T 60.003 / 5 | T 60.004 / 5 |
| `Problem14_label00` | true | S 1.580 / 4 | S 2.442 / 4 |
| `Problem15_label00` | false | T 60.008 / 3 | T 60.004 / 3 |
| `Problem16_label00` | false | T 60.002 / 4 | T 60.005 / 4 |
| `Problem17_label00` | true | T 60.006 / 3 | T 60.004 / 3 |
| `Problem18_label00` | false | U 28.174 / 4 | T 60.004 / 164 |
| `Problem19_label00` | true | T 60.006 / 3 | T 60.003 / 3 |
| `Problem19_label01` | true | T 60.017 / 3 | T 60.003 / 3 |

Summed wall seconds over ten pumps: 600.108 → 3.162; all ten
change from timeout to a correct proof. Over the twenty default ECA tasks,
wall sums are 849.575 → 844.973, with six SUCCESSFUL answers and fourteen
timeouts in each version. There are no wrong conclusive answers against YAML
and no lost default answers. These single-run time differences do not isolate
the effect of this producer from background load or other baseline revisions.

The candidate control has five SUCCESSFUL, six UNKNOWN and nine TIMEOUT
before; five SUCCESSFUL, five UNKNOWN and ten TIMEOUT after. Summed wall
time is 700.666 → 755.217 seconds. Maximum proposal counts are 31 → 236;
all thirty-state-global cases retain 31 proposals. The controls expose
checking cost: Problems05,11,18 complete bounded UNKNOWN before but time
out after. Total ECA proposals are 83 → 638 in default runs and 193 → 748
in controls. No conclusive answer is lost.

In default runs, small ECA cases still pay for refuted claims: Problem05
grows from 9 to 236
proposals and retires 183; Problem11 grows from 5 to 173 and retires 117;
Problem18 grows from 4 to 164 and retires 121. The default runs of all three
remain timeouts. The caps bound candidate growth, not solver time.

An eager initial experiment already proved all pumps, but slowed Problem10
from 4.298 s and five proposals to 16.462 s and 107 proposals; Problem14
changed from a 3.203 s proof with four proposals to a 60 s timeout with 164.
Both baseline proofs held at k=1, so relational proposals were unnecessary.
The final retry design emits only the original five/four proposals on these
two tasks and retains both proofs. The eager experiment is excluded from
the before/after tables above.

## Regression and native validation

| Reduction | Before | After | Native ASan+UBSan |
|---|---|---|---|
| `safe` | UNKNOWN 0.225 s, 2 candidates | SUCCESSFUL 0.187 s, 6 proposals, 3 dropped | no error |
| `false` | FAILED 0.159 s, 2 candidates | FAILED 0.196 s, 6 proposals, 4 dropped | error reached |

The safe reduction is promoted from KNOWNBUG to CORE. The false twin stays
FAILED and requires a dropped-candidate diagnostic; its specific
`water - 2*pump in [0,3)` proposal is refuted. Safe proves at k=1; false
fails at k=3. Native clang ASan+UBSan checks enumerate all 4096 six-round
Boolean input sequences, with no address or undefined-behavior diagnostics.
Leak detection is disabled; address and undefined-behavior checking remain
enabled. Finite native execution is a regression oracle, not the proof.

The producer unit cases check four proposals through two separate callees,
112 at eight cells, none at nine cells, exclusion of an escaping cell,
mixed global/phi relations and absence of eager relational proposals.
An existing retirement test now matches scalar x/z ranges precisely, so it
continues checking that exact division preserves x while refuting z, without
forbidding unrelated affine claims involving x.

| Ctest selection | Entries | Skipped | Failed | Wall seconds |
|---|---:|---:|---:|---:|
| Targeted checks | 13 | 0 | 0 | 10.03 |
| Specific false-relation retirement | 1 | 0 | 0 | 2.84 |
| First alternating partition | 2552 | 5 | 0 | 142.32 |
| Second alternating partition | 2552 | 5 | 0 | 183.71 |

## Benchmark-box follow-up: reject disproved proposals before installing them

The original implementation above is commit `0ff630408`. The box
comparison uses base `bf765fcc`, head `0ff630408`, incremental BMC and
k-induction, with 60-second limits: 597 product-lines and 150 ECA tasks.
Correct answers increase 635 → 664. Thirty-two minepumps change TIMEOUT →
TRUE at about 0.1 seconds, but ECA loses three answers. The ECA
rows give 64 TRUE / 15 FALSE / 71 TIMEOUT before and 63 / 13 / 74 after;
all conclusive rows agree with the local YAML expectations. Among the
thirteen FALSE tasks answered by both versions, summed CPU time grows
93.16 → 219.21 seconds, with a median head/base ratio of 3.68. Email FALSE
cases were reported about 1.6 times slower.

| Task | Base CPU s | Head CPU s | Base MB | Head MB | Base | Head |
|---|---:|---:|---:|---:|---|---|
| `Problem11_label15` | 6.51 | 44.77 | 556.10 | 611.69 | FALSE_REACH | FALSE_REACH |
| `Problem11_label07` | 36.62 | 60.06 | 902.28 | 606.30 | TRUE | TIMEOUT |
| `Problem10_label47` | 0.95 | 7.02 | 254.28 | 256.54 | FALSE_REACH | FALSE_REACH |
| `Problem11_label20` | 33.49 | 60.04 | 688.81 | 638.57 | FALSE_REACH | TIMEOUT |
| `Problem05_label11` | 59.22 | 60.22 | 1295.41 | 458.97 | FALSE_REACH | TIMEOUT |
| `Problem11_label29` | 6.61 | 52.23 | 598.91 | 606.00 | FALSE_REACH | FALSE_REACH |
| `Problem01_label37` | 0.93 | 3.88 | 114.12 | 264.32 | FALSE_REACH | FALSE_REACH |

The earlier twenty-task sample had fourteen timeouts and no answered FALSE
cases. It therefore did not expose these successful-counterexample costs.
Box CPU seconds and peak MB above are separate from the local wall times.

### Diagnosis and discarded experiment

The producer runs once, guarded by `additionalRecurrences`, not at every
bound. Refuted candidates already remain retired in these unnested cases.
In the box head, new proposals enter only `stepCandidates`, not the
reachable base list or its solver. Original local runs at 120 seconds time out on both Problem11
cases while still solving the k=1 step; Problem10_label47 returns FALSE in
43.133 seconds. The latter's completed base solves total only 0.037 seconds;
the expanded-step solves consume the extra time. Candidate construction and
walking are small compared with solving the initiation/consecution claims.

Temporary timing around `refuteRemaining` shows that its extra sweep is
not the main cost: on the instrumented Problem10 run, sweeps take 1.774
seconds out of 32.465 total. Ordinary solves of the remaining obligations
still take 14.769 and 9.198 seconds after earlier batches are removed. A
model-only retirement experiment still times out on the Problem11 cases
and slows Problem10 to 66.761 seconds. It is discarded; production query
order and the existing retirement algorithm remain unchanged.

### Structural cut

Require both operands to have non-full, non-singleton scalar proposals at
the selected header, consistently for globals and phis. A singleton partner
adds only a unary threshold; full-range arithmetic cells are outside this
finite-cell family. No scalar proposal becomes an assumption. Follow value
operands backward from calls, stores, conditional branches, switches and
callee returns; omit header phis used only for the entry function's return
status. Keep the original writer/constant caps before applying these filters,
so pruning a singleton cannot accidentally enable a previously oversized
writer. The new family is a subset of the original one.

Operand filtering alone reduces the Problem11 family from 173 proposals to
17, but still wastes checks: twelve claims contradict the actual initial
header values a4=1, a25=10. For example, a4+a25 is 11, outside [0,2).

The base walk now records exact operand constants at an unconditional
header visit and the guarded operands of its latest header visits. Reject
literal contradictions first. Check surviving proposals on the already
encoded bounded prefix, before installing step hypotheses. Its arithmetic
starts from actual initial values, rather than arbitrary havoc states, so
these initiation queries are much smaller. An exact prefix SAT model sweeps
other refuted proposals through the existing `refuteRemaining` utility.
Here UNSAT results remain valid when proposals are removed: the base solver
assumes none of them. Missing operands, unknown answers and conditional
candidate antecedents leave a proposal for the ordinary full-step checks.
Wrapping sums, remainder and alternative ranges match the consumer.

Constant-true unwinding cuts provide no model; screening obtains its own
SAT answers instead of reading an absent model. Initiation failures are
internal counterexamples to invariants, never program failures or new
assumptions. Observation storage is bounded per header and stops/frees once
the one-shot producer consumes it. Reads use the arrival's memory context,
restoring the previous context afterwards. The full step still checks every
accepted candidate, including its original initiation obligations.

This also screens ordinary lazy proposals when a concrete contradiction is
available. It does not impose a time limit, alter the bound schedule, guess
coefficients, or weaken proof obligations. Requiring bounded operands can
forego relations that would themselves bound full-range cells; that broader
relation family remains outside this finite-cell producer.

### Local remeasurements

Focus limits are 120 seconds; the pumps and earlier ECA sample use 60.
Flags, ILP32, property and compiler match the earlier local runs. Focus
before/after runs use saved original and patched binaries; the final focus
batch does not overlap broad ctest. Sample before columns are historical
local head measurements above, not new paired runs. Local wall times are
not box CPU times. S/F/T mean SUCCESSFUL/FAILED/TIMEOUT; C counts installed
proposal log entries, including original scalar claims. R counts pre-step
rejections, separated into literal and symbolic-prefix screening below.

| Focus task | Original: verdict wall / C | Fix: verdict wall / C | Literal R | Prefix R / seconds |
|---|---|---|---:|---|
| `Problem11_label15` | T 120.006 / 173 | F 25.192 / 5 | 12 | 0 / 0.000 |
| `Problem11_label07` | T 120.005 / 173 | S 97.717 / 5 | 12 | 0 / 0.000 |
| `Problem10_label47` | F 43.133 / 107 | F 4.150 / 5 | 8 | 10 / 0.001 |

Problem11 now installs no additional step candidates: all twelve surviving
finite-cell templates fail the literal entry point. Problem10 rejects eight
literal contradictions and ten more on the encoded prefix. Those ten
initiation checks take 0.001 seconds, avoiding all added consecution checks
and retaining the already-solved ordinary step instead of rebuilding it.
Reported final focus peaks are 539, 906 and 253 MB respectively. The old
Problem11 runs time out at k=1, so their smaller peaks do not measure the
same progress as the successful k=3 proof. Local variation matters: an earlier screened run of the TRUE Problem11 case
finished in 97.083 seconds; another reached the 120-second limit with only
five ordinary proposals. The final run above completes in 97.717 seconds.

#### Ten minepumps

| Task | Historical head: verdict wall / C | Fix: verdict wall / C | Literal R | Prefix R |
|---|---|---|---:|---:|
| `minepump_spec1_product57.cil` | S 0.232 / 16 | S 0.208 / 8 | 1 | 7 |
| `minepump_spec1_product58.cil` | S 0.285 / 27 | S 0.210 / 8 | 1 | 7 |
| `minepump_spec1_product59.cil` | S 0.292 / 27 | S 0.231 / 10 | 5 | 12 |
| `minepump_spec1_product60.cil` | S 0.284 / 27 | S 0.227 / 10 | 5 | 12 |
| `minepump_spec2_product49.cil` | S 0.292 / 28 | S 0.224 / 11 | 2 | 15 |
| `minepump_spec2_product50.cil` | S 0.359 / 42 | S 0.222 / 11 | 2 | 15 |
| `minepump_spec2_product51.cil` | S 0.356 / 42 | S 0.258 / 14 | 7 | 21 |
| `minepump_spec2_product52.cil` | S 0.363 / 42 | S 0.255 / 14 | 7 | 21 |
| `minepump_spec2_product57.cil` | S 0.313 / 28 | S 0.247 / 16 | 2 | 10 |
| `minepump_spec2_product58.cil` | S 0.386 / 42 | S 0.247 / 16 | 2 | 10 |

All ten remain SUCCESSFUL at k=1; summed wall time is 2.329 seconds.
Installed proposals total 118, down from 321 in the historical local head.

#### Earlier twenty ECA tasks

| Task | Historical head: verdict wall / C | Fix: verdict wall / C | Literal R | Prefix R |
|---|---|---|---:|---:|
| `Problem01_label00` | S 0.191 / 0 | S 0.192 / 0 | 0 | 0 |
| `Problem02_label00` | S 0.186 / 0 | S 0.187 / 0 | 0 | 0 |
| `Problem03_label00` | S 0.320 / 0 | S 0.321 / 0 | 0 | 0 |
| `Problem04_label00` | S 1.201 / 0 | S 1.211 / 0 | 0 | 0 |
| `Problem05_label00` | T 60.006 / 236 | T 60.007 / 11 | 173 | 4 |
| `Problem06_label00` | T 60.008 / 31 | T 60.006 / 31 | 0 | 0 |
| `Problem07_label00` | T 60.009 / 0 | T 60.004 / 0 | 0 | 0 |
| `Problem08_label00` | T 60.005 / 0 | T 60.029 / 0 | 0 | 0 |
| `Problem09_label00` | T 60.004 / 0 | T 60.024 / 0 | 0 | 0 |
| `Problem10_label00` | S 1.173 / 5 | S 1.087 / 5 | 0 | 0 |
| `Problem11_label00` | T 60.005 / 173 | T 60.006 / 5 | 12 | 0 |
| `Problem12_label00` | T 60.008 / 4 | T 60.005 / 4 | 0 | 0 |
| `Problem13_label00` | T 60.006 / 5 | T 60.010 / 5 | 0 | 0 |
| `Problem14_label00` | S 1.809 / 4 | S 1.638 / 4 | 0 | 0 |
| `Problem15_label00` | T 60.003 / 3 | T 60.003 / 3 | 0 | 0 |
| `Problem16_label00` | T 60.014 / 4 | T 60.012 / 4 | 0 | 0 |
| `Problem17_label00` | T 60.008 / 3 | T 60.007 / 3 | 0 | 0 |
| `Problem18_label00` | T 60.010 / 164 | T 60.005 / 4 | 48 | 0 |
| `Problem19_label00` | T 60.004 / 3 | T 60.011 / 3 | 0 | 0 |
| `Problem19_label01` | T 60.003 / 3 | T 60.007 / 3 | 0 | 0 |

The ECA sample retains six SUCCESSFUL answers and fourteen timeouts, with
no lost or wrong conclusive answers. Summed wall time is 844.772 seconds;
installed proposals total 85, down from 638 in the historical local head.

### Validation

Producer/walker units cover bounded and singleton operands, return-only
phis, the unchanged nine-cell cap, wrapping arithmetic, remainder, disjoint
ranges, missing operands, guarded arrivals, resumed observations, memory
context restoration, prefix encoding and stopping dead observations. Pump
safe stays CORE; its false twin stays FAILED.

| Ctest selection | Entries | Skipped | Failures | Wall s |
|---|---:|---:|---:|---:|
| Targeted | 13 | 0 | 0 | 5.77 |
| First alternating partition | 2552 | 5 | 0 | 162.45 |
| Second alternating partition | 2552 | 5 | 0 | 180.78 |

The touched independent-retirement C test now defines reach_error through
__VERIFIER_error, uses the property file and returns explicitly. Native
clang ASan+UBSan checks all 256 four-round branch sequences; both pump twins
also pass their 4096 six-round native oracles. No sanitizer errors occur;
leak detection remains disabled.

## Benchmark-box recheck of the fix

The fix (with main merged in) against main at `d8f9f4bb1` on the same 747
tasks, 60 s CPU: correct answers 632 → 663. The 32 minepumps go from
TIMEOUT to TRUE at about 0.07 s. One answer is lost: Problem05_label11,
which main found FALSE in 58.5 s, just under the limit, times out (its
peak memory falls from 1,293 to 395 MB). The 14 ECA FALSE tasks both
answer take 148 s before and 149 s after, so the counterexample slowdown is
gone, and the 631 answers both give take 374 s and 375 s. Eight elevator
spec13 tasks that ran out of memory on main time out instead. Problem11_label07
and label20 time out on both, since main itself no longer answers them.

Follow-up issues: broader unbounded-cell relation families, escaped or aggregate cells, and nontermination witnesses are recorded here only.

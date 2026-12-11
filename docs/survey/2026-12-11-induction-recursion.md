# Recursion at the k-induction boundary (#1441)

The initial full screen with `--max-k-step 2` finds **83 task/property pairs** whose first
`Inductive step unavailable` message is `k-induction through recursion`: **78
no-overflow and 5 unreach-call**. The structural partition is 2 missed direct
tail cases, 33 direct linear cases with work after the call, 18 mutual cases,
and 30 branching/nested cases. None recurses through a function pointer.
Depth bounds overlap these structures: 34 have small fixed-entry bounds and
another 18 have explicit input-domain bounds. These counts describe the
recursion obstacle, not promised new proofs.

The normal-budget rerun answers **35 of these tasks correctly**: 32
SUCCESSFUL and 3 FAILED, all under no-overflow. Every successful run is
proved by the base case with complete unwinding. The other **48 time out**
at 30 seconds: 43 no-overflow and all 5 unreach-call tasks. The earlier
"32 currently UNKNOWN" target was an artifact of screening with
`--max-k-step 2`, not a normal-flags limitation.

Drop the bounded-depth recommendation: **28 of 34 small fixed-entry tasks
are already answered by complete base-case unwinding**. The six remaining
ones report loop-unwinding obstacles. Recommend investigating narrow
return-CFG normalization for **2 still-unanswered missed tail cases**;
that would remove two recursion obstacles, not guarantee two proofs.
The next larger specialized target is a tail-only mutual-SCC dispatcher
for **5 still-unanswered tasks**. This remains a survey only.

## Measurement

The baseline uses main at commit `4efb5fc4bc727758a0f6e8c73dcf082d9fa4fcba`
and its matching frontend. Benchmarks are sv-benchmarks commit
`7512b3bc770334ca27c143bcdcc85ca3d15b79da`. Network access was unavailable.

Read every YAML named by `<novf-list>` and `<reach-list>`, resolve its input
paths and matching property relative to that YAML, and select `-m32` for
ILP32 or `-m64` for LP64. The initial screening command is:

```sh
taskset -c 60-79 python3 <main>/vereda.py \
  --bin <main>/build-codex/vereda --clang <llvm-23>/bin/clang \
  <input-files> --property-file <matching-property.prp> <-m32-or-m64> \
  --incremental-bmc --k-induction --max-k-step 2
```

The controller runs at most 20 task commands concurrently on CPUs 60–79,
with a ten-second wall deadline including compilation. On timeout it kills
the command's entire process group and collects its output. The controller
itself has a 6,000-second `gnutimeout -s KILL` bound. Filtering uses the first
message containing `Inductive step unavailable`, including messages printed
before timeout; it does not search for recursion anywhere in the output.
An initial launch used invalid `--32`/`--64` flags; it was superseded by the
complete corrected run. That discarded controller briefly overlapped the
corrected sweep, compiling inputs but failing verifier argument parsing;
the corrected sweep itself has 20 workers. Every final row has a valid model flag; there are
exactly 9,347 distinct requested task/property pairs, without missing rows.

| Property | Tasks | SUCCESSFUL | FAILED | UNKNOWN | Ten-second kills | First refusal recursion |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| no-overflow | 8,149 | 3,788 | 2,453 | 1,775 | 133 | 78 |
| unreach-call | 1,198 | 267 | 161 | 663 | 107 | 5 |

Timeouts are separate from the UNKNOWN exit-code column. There are no frontend
error exits and no conclusive result disagrees with its YAML expectation.
All 83 retained runs finish within ten seconds: 81 UNKNOWN, 2 SUCCESSFUL,
0 FAILED. The successes are `recursive-simple/fibo_2calls_4-{1,2}.yml` under
no-overflow: a refusal at an earlier bound does not preclude a later complete
BMC proof. The retained models are 55 ILP32 and 28 LP64.

Raw commands, combined outputs, models, expectations, exit codes and timings
are preserved as local review evidence, along with prepared IR and the CFG
experiment. The full per-task normal-budget outcomes are recorded below.

## Normal-flags rerun and correctness

Rerun exactly the 83 selected task/property pairs with the same main binary,
frontend, clang, YAML model and property. Remove `--max-k-step` entirely:

```sh
taskset -c 60-79 gnutimeout -s KILL 30 python3 <main>/vereda.py \
  --bin <main>/build-codex/vereda --clang <llvm-23>/bin/clang \
  <input-files> --property-file <matching-property.prp> <-m32-or-m64> \
  --incremental-bmc --k-induction
```

The actual controller enforces the equivalent 30-second wall deadline
including compilation, kills the entire task process group on expiration,
and uses an isolated working directory per task. There are at most 20
concurrent task commands, all inheriting CPU affinity 60–79. A separate
240-second controller deadline bounds the whole rerun. All 83 rows completed
and preserve command, output, elapsed time, exit code and YAML expectation.

| Property | Rerun | SUCCESSFUL, right | FAILED, right | Wrong | UNKNOWN exit | TIMEOUT |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| no-overflow | 78 | 32 | 3 | 0 | 0 | 43 |
| unreach-call | 5 | 0 | 0 | 0 | 0 | 5 |
| Total | 83 | 32 | 3 | 0 | 0 | 48 |

"Right" means agreement of the final conclusive result with the task's YAML
`expected_verdict`, not an independent proof audit. TIMEOUT means killed
without a final verifier answer; its correctness is unassessed, not wrong.
There are no error exits. All 32 SUCCESSFUL runs print `Proved by base case
(complete unwinding)`. The three correct overflow failures are
`termination-numeric/Binomial.yml`, `MultCommutative-1.yml` and
`TerminatorRec02.yml`. For example, `recursive-simple/id_i5_o5-1.yml`
is proved by complete base-case unwinding at bound 7.

## What the loader already covers

`src/ir/load.cpp:eliminateTailRecursion` runs after mem2reg/SROA, InstCombine,
sanitizer preparation and unreachable-function pruning, before loop-simplify
and LCSSA. For each directly self-recursive function it runs LLVM 23
`TailCallElimPass` on a clone with self-calls redirected to that clone. Only
if **every direct self-call disappears** does it rerun the pass on the real
function. Failed probes leave the original intact, avoiding mixed recursion
and loop bounds. Surviving original instructions retain their identities;
new tail hints on surviving ordinary calls are removed.

This already handles ordinary direct self-tail calls, compatible void and
constant-return cases, and LLVM-supported associative accumulator forms.
It is not an SCC transformation and does not eliminate mutual recursion.
Its accumulator patterns do not justify moving checked overflow operations,
post-return assertions, stores or frees across recursive calls.

The two missed tail cases are:

* `termination-crafted/Binary_Search-2.yml`: the recursive results flow through
  `cleanup` and then `return`, both with PHIs. A self-call is followed by a
  branch to another forwarding block, rather than the return shape LLVM's
  pass recognizes. There are two alternative calls, but at most one per
  activation; neither needs a continuation.
* `recursified_nla-digbench/recursified_egcd3-ll.yml`: the innermost generated
  recursive helper is already a loop. Two outer helpers remain recursive;
  their tail calls branch to a shared void return. Locals are passed to
  helpers and have lifetime markers, so subsequent induction admission must
  still audit allocations and lifetimes even after removing recursion.

As a diagnostic only, run
`opt -S -passes='function(simplifycfg,tailcallelim)'` on prepared IR for each
of the 83 retained tasks. Exactly these **two** lose every reachable
call-graph cycle. The other 81 retain cycles. This confirms the missed CFG
shape; it is not a verification before/after experiment or authorization to
insert general SimplifyCFG into the loader. Such a pass also changes block
names, witness paths and other functions. A production extension should
normalize only provably side-effect-free return-forwarding chains/PHIs in
the clone and original, retain the all-or-nothing test, and preserve debug
records/weak handles. No implementation or verifier gain is claimed here.

## Sound admission and cost

`src/walker/walker.cpp:inductionCalls` audits the reachable call graph before
walking an arbitrary loop-header state. Its active-function set throws on a
cycle. Removing that check would let recursion cuts stand in for completed
transitions, omitting suspended callers and their checks after return. Safety
of the first two frames is not a proof about the rest of the stack.

The following counts concern only the **48 tasks main leaves unanswered**
in the normal-flags 30-second run. "Reach" means removing the recursion
obstacle for this many tasks; other admission restrictions or inconclusive
induction obligations may remain. No new conclusive gains were measured.

| Structure (disjoint) | no-overflow | unreach-call | Sound route | Principal cost |
| --- | ---: | ---: | --- | --- |
| Missed direct tail recursion | 2 | 0 | Exact return-CFG normalization, then existing complete elimination and loop admission checks | Linear CFG/PHI processing and clone/probe work; preserve debug/witness identities |
| Direct linear recursion with work after return | 11 | 5 | Verified accumulator pattern, or input/output and memory contracts proved by call-depth induction | Return continuations, intermediate overflow checks and frame/memory state; contract discovery and solver obligations |
| Mutual recursion | 7 | 0 | Tail-only SCC dispatcher for 5; simultaneous call-depth contracts for the other 2 | Function tag, argument state and dispatch branches; non-tail SCCs also require continuations/contracts |
| Direct branching or nested recursion | 23 | 0 | Depth-inductive summaries for every recursive child and return relation | Naive expansion can be exponential or worse; relational summaries and arithmetic invariants |
| Recursion through function pointer | 0 | 0 | Prove a complete target set or retain guarded dispatch, then apply the appropriate SCC method | Target-set/dispatch growth plus recursion cost; unknown targets must refuse |
| Total | 43 | 5 | 48 unanswered tasks | |

The full screened structural partition was 2 tail, 33 linear/post-call,
18 mutual and 30 branching/nested. Normal execution answers 17 of the
linear group, 11 mutual and 7 branching/nested; both tail cases remain.

Linear means at most one recursive invocation on any path through an
activation, not one syntactic call site. Thus `MultCommutative` belongs here
despite its alternative negative-argument tail call. Its other arm has an
addition after return, so complete elimination is still refused. Similarly,
the `id` additions, Hanoi's multiply/add, factorial multiplication, saturating
`id_b` return logic, `check` postconditions, and `chunk`'s `free` are real
continuations. Reassociating signed arithmetic can change which intermediate
operation overflows; ordinary algebraic associativity is insufficient.

The **remaining mutual group of 7** consists of 3 EvenOdd tasks,
2 `mutual_simple` tasks and 2 `MutualRecursion` tasks. The first five
have exclusively tail calls along the cycle; the two crafted
`MutualRecursion` tasks branch and combine recursive results after return.
The 8 two-function Fibonacci cases, 2 `id2` cases and `simple-recursive`
are already proved by complete unwinding and no longer contribute to the
target count. `simple-recursive` uses data pointers and direct
`foo -> plus -> foo` calls, not function pointers. None of the screened
prepared call cycles contains an indirect edge; earlier guarded indirect-call
lowering is not the cause of these recursion refusals.

For depth induction, a summary must relate entry arguments and memory to
return values and modified memory, including aliasing, allocation identities
and lifetime effects. Prove the leaf case and the body with smaller-depth
calls satisfying their summaries; prove all assertions/overflow checks both
before and after those calls. Mutual SCCs need simultaneous hypotheses.
Safety of finite prefixes alone does not establish the return relation or
termination. Retain obligations for nonreturning paths as well. Caller loops
still need their own valid arbitrary-state transition proof.

## Bounded-depth overlay and revised recommendation

Depth bounds overlap structural categories. Among all 83 screened tasks,
52 have explicit entry bounds: 34 small fixed-entry cases and another
18 with numeric/length guards. On normal flags, **31 of those 52 are
already proved by complete unwinding**; 21 time out. The 21 consist of
6 small fixed-entry and 15 additional guarded cases. This is not a count
of every possible derived bound on machine-integer recursion.

| Small fixed-entry family | Screened | Base-case proofs | Still unanswered |
| --- | ---: | ---: | ---: |
| `recursive-simple/id_i{5,10,15,20,25}_o*-{1,2}` | 10 | 10 | 0 |
| `recursive-simple/id2_i5_o5-{1,2}` | 2 | 2 | 0 |
| `recursive-simple/fibo_{5,7,10}-{1,2}` | 6 | 6 | 0 |
| `recursive-simple/fibo_2calls_{4,5,6,8}-{1,2}` | 8 | 8 | 0 |
| `recursive/Fibonacci02` | 1 | 1 | 0 |
| `recursive-with-pointer/simple-recursive` | 1 | 1 | 0 |
| `argv-c/plexinc_plex-home-theater-public_fstrcmp_tract` | 1 | 0 | 1 |
| `loop-industry-pattern/ofuf_{1,2,3,4,5}` | 5 | 0 | 5 |
| Total | 34 | 28 | 6 |

The six fixed-entry timeouts are not evidence for missing depth handling.
The tractable-string fstrcmp run last reports an unwinding assertion in
`similar_text`'s loop at bound 3, then times out while resuming bound 7.
All five `ofuf` runs last report the GCD helper's loop unwinding assertion
at bound 11, then time out solving bound 13. Their fold recursion starts
at literal length 4 and bottoms out at 2; bounding that recursion alone
does not discharge those helper-loop obligations. Thus the previous
recommendation to target 34 bounded cases is withdrawn.

The other 15 bounded-entry timeouts are 5 Ackermann, 5 Fibonacci,
`recHanoi01`, bounded MultCommutative, 2 elimination-max and the
nondeterministic bounded-string fstrcmp. Small numeric input guards can
still imply huge depths (Ackermann), exponential call trees (Fibonacci),
or large symbolic memory/loop problems (elimination-max permits sizes
approaching 2^29). The other three guarded Hanoi tasks are already proved
by complete unwinding. Additional derived bounds, for example `_log`'s
logarithmic depth, do not make useful targets either when main already
answers them: `_log` is also proved by the base case here.

If bounded calls are admitted inside induction in future, completeness
must be checked under the arbitrary loop-header state, including every
return continuation and feasible depth cut. A bound established only
from main's arguments is insufficient. For standalone bounded programs,
complete BMC already supplies the proof and needs no recursive induction.

Recommend the **narrow return-CFG extension, targeting 2 still-unanswered
no-overflow tasks**, as the smallest next investigation. Both missed tail
cases still time out normally, and the existing LLVM probe eliminates
their cycles after CFG simplification. Implement only exact side-effect-free
return forwarding, preserving the all-or-nothing elimination check and
debug/witness identities. Expected reach is **2 recursion obstacles**, with
**0 established additional proofs**: egcd3 still needs allocation/lifetime
and nested-loop admission, and binary search still needs a valid inductive
arithmetic invariant. This is a recommendation, not an implementation.

A tail-only mutual-SCC dispatcher is the next specialized option, reaching
**5 still-unanswered tasks** with a larger state/dispatch transformation.
General call-depth contracts could target the remaining 41 non-tail tasks
(16 linear, 23 direct branching/nested, 2 non-tail mutual), but require
a new mechanism with substantially greater proof and validation cost.
Do not count the 35 tasks main already answers as expected gains.

## Validation and retained task inventory

No verifier source, tests or benchmark inputs changed. No new C tests were
created, so native ASan/UBSan checks and the conditional 30-second
implementation before/after run do not apply. The 83 prepared IR modules
were inspected for recursive call cycles and subjected to the diagnostic
LLVM pass experiment above. The local build succeeded with cached dependencies.
The requested ctest halves report `100% tests passed, 0 tests failed out of
2081` (65.56 seconds, 3 skipped) and `100% tests passed, 0 tests failed out of
2080` (74.44 seconds, 2 skipped): 4,156 passed and 5 skipped in total.

Inventory below uses paths relative to `sv-benchmarks/c/`. `F` marks the
34 small fixed-entry cases; `G` marks the additional 18 guarded cases; `—`
means neither tag, without asserting an absence of other bounds. Outcomes
are from the **normal-flags 30-second rerun**. `Yes` records agreement with
the YAML; `Unassessed` records a timeout without a verifier answer. Time
includes frontend compilation and uses a shared machine. Every conclusive
result below is right according to its YAML expectation.

| YAML task | Property | Structure | Depth | Expected safe | Final outcome | Right? | Seconds |
| --- | --- | --- | --- | --- | --- | --- | ---: |
| recursive/Ackermann01-2.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.018 |
| recursive/Ackermann02.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.022 |
| recursive/Ackermann03.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.022 |
| recursive/Ackermann04.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.019 |
| recursive/EvenOdd01-1.yml | no-overflow | mutual | — | true | TIMEOUT | Unassessed | 30.084 |
| recursive/EvenOdd03.yml | no-overflow | mutual | — | true | TIMEOUT | Unassessed | 30.086 |
| recursive/Fibonacci01-1.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.109 |
| recursive/Fibonacci02.yml | no-overflow | branching/nested | F | true | SUCCESSFUL | Yes | 0.138 |
| recursive/Fibonacci03.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.120 |
| recursive/Fibonacci04-overflow.yml | no-overflow | branching/nested | — | false | TIMEOUT | Unassessed | 30.126 |
| recursive/Fibonacci04.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.162 |
| recursive/Fibonacci05-overflow.yml | no-overflow | branching/nested | — | false | TIMEOUT | Unassessed | 30.125 |
| recursive/Fibonacci05.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.121 |
| recursive/MultCommutative-2.yml | no-overflow | linear/post-call | G | true | TIMEOUT | Unassessed | 30.019 |
| recursive/recHanoi01.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.096 |
| recursive/recHanoi02-2.yml | no-overflow | linear/post-call | G | true | SUCCESSFUL | Yes | 0.235 |
| recursive/recHanoi03-2.yml | no-overflow | linear/post-call | G | true | SUCCESSFUL | Yes | 0.242 |
| recursive-simple/fibo_10-1.yml | no-overflow | branching/nested | F | true | SUCCESSFUL | Yes | 0.148 |
| recursive-simple/fibo_10-2.yml | no-overflow | branching/nested | F | true | SUCCESSFUL | Yes | 0.289 |
| recursive-simple/fibo_2calls_4-1.yml | no-overflow | mutual | F | true | SUCCESSFUL | Yes | 0.162 |
| recursive-simple/fibo_2calls_4-2.yml | no-overflow | mutual | F | true | SUCCESSFUL | Yes | 0.232 |
| recursive-simple/fibo_2calls_5-1.yml | no-overflow | mutual | F | true | SUCCESSFUL | Yes | 0.162 |
| recursive-simple/fibo_2calls_5-2.yml | no-overflow | mutual | F | true | SUCCESSFUL | Yes | 0.194 |
| recursive-simple/fibo_2calls_6-1.yml | no-overflow | mutual | F | true | SUCCESSFUL | Yes | 0.161 |
| recursive-simple/fibo_2calls_6-2.yml | no-overflow | mutual | F | true | SUCCESSFUL | Yes | 0.151 |
| recursive-simple/fibo_2calls_8-1.yml | no-overflow | mutual | F | true | SUCCESSFUL | Yes | 0.174 |
| recursive-simple/fibo_2calls_8-2.yml | no-overflow | mutual | F | true | SUCCESSFUL | Yes | 0.155 |
| recursive-simple/fibo_5-1.yml | no-overflow | branching/nested | F | true | SUCCESSFUL | Yes | 0.162 |
| recursive-simple/fibo_5-2.yml | no-overflow | branching/nested | F | true | SUCCESSFUL | Yes | 0.158 |
| recursive-simple/fibo_7-1.yml | no-overflow | branching/nested | F | true | SUCCESSFUL | Yes | 0.233 |
| recursive-simple/fibo_7-2.yml | no-overflow | branching/nested | F | true | SUCCESSFUL | Yes | 0.230 |
| recursive-simple/id2_i5_o5-1.yml | no-overflow | mutual | F | true | SUCCESSFUL | Yes | 0.160 |
| recursive-simple/id2_i5_o5-2.yml | no-overflow | mutual | F | true | SUCCESSFUL | Yes | 0.159 |
| recursive-simple/id_b3_o2-2.yml | no-overflow | linear/post-call | — | true | TIMEOUT | Unassessed | 30.015 |
| recursive-simple/id_b3_o5-2.yml | no-overflow | linear/post-call | — | true | TIMEOUT | Unassessed | 30.016 |
| recursive-simple/id_b5_o10-2.yml | no-overflow | linear/post-call | — | true | TIMEOUT | Unassessed | 30.013 |
| recursive-simple/id_i10_o10-1.yml | no-overflow | linear/post-call | F | true | SUCCESSFUL | Yes | 0.147 |
| recursive-simple/id_i10_o10-2.yml | no-overflow | linear/post-call | F | true | SUCCESSFUL | Yes | 0.147 |
| recursive-simple/id_i15_o15-1.yml | no-overflow | linear/post-call | F | true | SUCCESSFUL | Yes | 0.150 |
| recursive-simple/id_i15_o15-2.yml | no-overflow | linear/post-call | F | true | SUCCESSFUL | Yes | 0.155 |
| recursive-simple/id_i20_o20-1.yml | no-overflow | linear/post-call | F | true | SUCCESSFUL | Yes | 0.269 |
| recursive-simple/id_i20_o20-2.yml | no-overflow | linear/post-call | F | true | SUCCESSFUL | Yes | 0.225 |
| recursive-simple/id_i25_o25-1.yml | no-overflow | linear/post-call | F | true | SUCCESSFUL | Yes | 0.207 |
| recursive-simple/id_i25_o25-2.yml | no-overflow | linear/post-call | F | true | SUCCESSFUL | Yes | 0.160 |
| recursive-simple/id_i5_o5-1.yml | no-overflow | linear/post-call | F | true | SUCCESSFUL | Yes | 0.158 |
| recursive-simple/id_i5_o5-2.yml | no-overflow | linear/post-call | F | true | SUCCESSFUL | Yes | 0.157 |
| recursive-with-pointer/simple-recursive.yml | no-overflow | mutual | F | true | SUCCESSFUL | Yes | 0.161 |
| recursified_nla-digbench/recursified_egcd3-ll.yml | no-overflow | tail | — | true | TIMEOUT | Unassessed | 30.047 |
| verifythis/elimination_max_rec.yml | no-overflow | linear/post-call | G | true | TIMEOUT | Unassessed | 30.056 |
| verifythis/elimination_max_rec_onepoint.yml | no-overflow | linear/post-call | G | true | TIMEOUT | Unassessed | 30.039 |
| termination-memory-linkedlists/cll_by_lseg-alloca-1.yml | no-overflow | linear/post-call | — | false | TIMEOUT | Unassessed | 30.012 |
| termination-recursive-malloc/chunk3.yml | no-overflow | linear/post-call | — | false | TIMEOUT | Unassessed | 30.007 |
| termination-recursive-malloc/mutual_simple.yml | no-overflow | mutual | — | true | TIMEOUT | Unassessed | 30.063 |
| termination-recursive-malloc/mutual_simple2.yml | no-overflow | mutual | — | true | TIMEOUT | Unassessed | 30.020 |
| argv-c/plexinc_plex-home-theater-public_fstrcmp.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.031 |
| argv-c/plexinc_plex-home-theater-public_fstrcmp_tract.yml | no-overflow | branching/nested | F | true | TIMEOUT | Unassessed | 30.038 |
| termination-crafted/Binary_Search-2.yml | no-overflow | tail | — | true | TIMEOUT | Unassessed | 30.120 |
| termination-crafted/MutualRecursion_1a.yml | no-overflow | mutual | — | true | TIMEOUT | Unassessed | 30.059 |
| termination-crafted/MutualRecursion_1b.yml | no-overflow | mutual | — | true | TIMEOUT | Unassessed | 30.075 |
| termination-crafted/NestedRecursion_1a-2.yml | no-overflow | branching/nested | — | true | TIMEOUT | Unassessed | 30.006 |
| termination-crafted/NestedRecursion_1b.yml | no-overflow | branching/nested | — | true | TIMEOUT | Unassessed | 30.007 |
| termination-crafted/NestedRecursion_1c.yml | no-overflow | branching/nested | — | true | TIMEOUT | Unassessed | 30.014 |
| termination-crafted/NestedRecursion_1d.yml | no-overflow | branching/nested | — | true | TIMEOUT | Unassessed | 30.010 |
| termination-crafted/NestedRecursion_2b.yml | no-overflow | branching/nested | — | true | TIMEOUT | Unassessed | 30.005 |
| termination-crafted/NestedRecursion_2c.yml | no-overflow | branching/nested | — | true | TIMEOUT | Unassessed | 30.014 |
| termination-numeric/Ackermann01-1.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.019 |
| termination-numeric/Binomial.yml | no-overflow | linear/post-call | — | false | FAILED | Yes | 0.178 |
| termination-numeric/EvenOdd01-2.yml | no-overflow | mutual | — | true | TIMEOUT | Unassessed | 30.049 |
| termination-numeric/Fibonacci01-2-overflow.yml | no-overflow | branching/nested | — | false | TIMEOUT | Unassessed | 30.084 |
| termination-numeric/Fibonacci01-2.yml | no-overflow | branching/nested | G | true | TIMEOUT | Unassessed | 30.082 |
| termination-numeric/LogRecursive.yml | no-overflow | linear/post-call | — | true | SUCCESSFUL | Yes | 2.432 |
| termination-numeric/MultCommutative-1.yml | no-overflow | linear/post-call | — | false | FAILED | Yes | 0.162 |
| termination-numeric/Parts.yml | no-overflow | branching/nested | — | true | TIMEOUT | Unassessed | 30.032 |
| termination-numeric/TerminatorRec02.yml | no-overflow | linear/post-call | — | false | FAILED | Yes | 10.373 |
| termination-numeric/TwoWay.yml | no-overflow | linear/post-call | — | true | TIMEOUT | Unassessed | 30.013 |
| termination-numeric/recHanoi02-1.yml | no-overflow | linear/post-call | G | true | SUCCESSFUL | Yes | 0.227 |
| termination-numeric/rec_counter1.yml | no-overflow | linear/post-call | — | true | TIMEOUT | Unassessed | 30.006 |
| termination-numeric/rec_counter3.yml | no-overflow | linear/post-call | — | true | TIMEOUT | Unassessed | 30.009 |
| loop-industry-pattern/ofuf_1.yml | unreach-call | linear/post-call | F | true | TIMEOUT | Unassessed | 30.048 |
| loop-industry-pattern/ofuf_2.yml | unreach-call | linear/post-call | F | true | TIMEOUT | Unassessed | 30.066 |
| loop-industry-pattern/ofuf_3.yml | unreach-call | linear/post-call | F | true | TIMEOUT | Unassessed | 30.061 |
| loop-industry-pattern/ofuf_4.yml | unreach-call | linear/post-call | F | true | TIMEOUT | Unassessed | 30.052 |
| loop-industry-pattern/ofuf_5.yml | unreach-call | linear/post-call | F | true | TIMEOUT | Unassessed | 30.049 |

Follow-up issues: #1485 (tail calls behind forwarding return blocks, and mutual tail recursion). Call-depth induction for linear and branching recursion is a larger mechanism, not filed until those land.

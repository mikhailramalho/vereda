# Heap pointer copies in text counterexamples

This is a deliberately partial implementation of #525. On main, the text
counterexample for `p = malloc(...); q = p; assert(q != p);` omits both
pointer values. It can now print `q = p;`: an earlier, still known source
binding names the same heap object. The initial allocation remains omitted.
No allocation expression, helper-return expression, member assignment or
nonzero-offset expression is reconstructed. The YAML witness is unchanged.

Merged PR #529 implemented names for stack/global objects, subobjects,
functions, null and outside addresses. It explicitly left unnamed heap
objects for a later part of #525. Its two existing pointer regressions have
the same source and expectations here; both still pass.

## Naming boundary

Only whole SSA pointer locals at their function's own lexical scope qualify.
They need a known object pointer type of the target width, a C identifier,
known source location and ordinary non-inlined debug records. A source name
that also names a global is excluded: global-to-SSA promotion can create a
synthetic local debug variable for it. Fragmented, address-backed, shadowed,
unavailable and non-dominating updates disqualify a variable throughout its
function. This intentionally loses useful names rather than inventing one.

The renderer follows reached assignments in trace order. It removes the
left-hand variable's old binding before choosing a right-hand name, compares
the concrete object and offset under the solver's model, and accepts only
offset zero and an identical debug pointee type. The right-hand binding must
be on an earlier source line in the same file. Bindings are recorded even
when the initial malloc value itself cannot be printed. Reassignment removes
an old holder, and a self-assignment is never fabricated.

A trace-only invocation token distinguishes repeated and recursive calls.
It is allocated monotonically by the trace, never reused after suffix
rollback, and copied with existing frame checkpoints. Saturation yields an
unknown token and omits aliases. A change of assignment context clears the
holder map, so returning through a callee may conservatively lose caller
names. Existing scalar and named-object output keeps its prior deduplication.
Heap-copy deduplication also checks the invocation and object ID.

Any visited real free, including one reached through realloc or a defined
wrapper, disables all holder names for that entire trace. The generic
unknown-bodyless-call fallback and an unexpectedly unavailable eligible SSA
binding do the same. This is conservative across paths and resumptions,
including assignments before the uncertain effect. There is no new event
kind, callgraph analysis or allocation replay machinery.

Register-only inline asm keeps main's existing declared-effects boundary:
nondeterministic register outputs and no modeled memory or lifetime effect.
An asm memory clobber or indirect memory output refuses before a
counterexample. A broader asm-havoc implementation (#912) must preserve
heap-alias invalidation when its effects are uncertain. None of the 18
prepared guardrail modules contains an inline-asm call.

The allocator only records the already assigned heap object IDs. Object
rollback truncates those flags along with existing names. No new encoder
terms, memory operations, assumptions or checks are generated. The trace
step remains 72 bytes on this x86-64 build: the eligibility bit and token
occupy existing padding. Library model bitcode is byte-identical to base.

## Correctness checks

The exact baseline is main commit
`25febe36d7aedef77d4ed599212eefa073e4e3b8`. Both binaries were built in the
same isolated Release/GCC 15 build with LLVM 23.1.6, camada 0.27 and mimalloc
3.7.0; the baseline binary and unchanged model bitcode were saved before any
source edits. Source and binaries were frozen during all suites and timings.

The 17 new configurations cover the initial copy, holder replacement,
repeated calls with identical pointer values, recursive scope, a callee
resumed through bounds 1--4 and called again, unavailable debug values,
lexical/address-backed/interior-pointer exclusions, free/reallocation and
text versus YAML output. Eight positive text expectations fail on the exact
baseline; all nine conservative controls already pass there. All 17 pass on
the candidate. The wider focused selection passes 23/23 configurations.

The full Vereda selection passes 1,981 configurations with no failures and
one existing `path_facts_late_branch` skip, in 159.28 seconds. A stratified
937-configuration imported selection has no failures and 477 expected skips,
in 87.22 seconds. The two correctness selections used six and four workers
concurrently, respectively, for a combined cap of ten on CPUs 0--9. These
elapsed times are validation records, not performance comparisons.

For the same reach-error input and flags, base/head YAML is byte-identical at
both pointer widths after replacing only the random UUID and creation time.
Input hashes, nondeterministic return waypoint, target, data model and every
other byte remain identical. The witness writer itself is untouched.

All 18 historical guardrail inputs have byte-identical prepared IR after
removing the temporary ModuleID line. Five bounded SMT comparisons are also
byte-identical after removing progress/statistic banners: new copy,
recursive-scope and lifetime cases, plus historical cases 9 and 10 at unwind
2. The latter have 47,076 and 34,734 normalized bytes, respectively. These
checks support the intended display-only boundary; they are not a claim
that native addresses are C expressions or that omitted debug information
can be reconstructed.

## Paired measurements

The historical 18-input screen uses the original manifest and fixture bytes
from SV-Benchmarks revision
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25`. All copied source hashes match
that revision. Cases 1--17 use their YAML data model, incremental BMC and the
unreach-call property; case 18 retains its historical unlimited-k-step flags.
Each pair uses the same recorded CPU, alternating base/head order, a
200-second wall cap and 6,000,000,000-byte address-space cap. Three workers
run on CPUs 0--2 after all own builds and correctness work finish. Actual
affinity, observed CPU, argv, cwd, environment, order and caps are recorded
per execution. Incomplete executions have censored CPU and RSS values.

All 18 verdicts match; all 36 executions finish without censoring or
errors. The largest CPU ratio is 1.0451 on case 9, an increase of only
0.06 seconds. Among the long cases the maximum is case 4, 99.22 to 103.36
CPU seconds (+4.17%). The maximum RSS increase is 2.69% on case 12.
Uthash changes from 95.57 to 98.48 CPU seconds (+3.04%) and from 517.1 to
520.3 MiB (+0.61%). No material regression is flagged. These shared-host
measurements support a small display change; they do not establish a
speedup. No repeats or further tuning were needed.

Completed CPU totals are 1339.36 seconds for base and 1346.62 for head.
The aggregate is diagnostic; each pair retains its individual measurements.

B/H means base/head; RSS is maximum resident memory in MiB. F and S are
FAILED and SUCCESSFUL verdicts, respectively.

| ID | CPU B/H (s) | Wall B/H (s) | RSS B/H (MiB) | Result |
| -- | ----------- | ------------ | ------------- | ------ |
| 1 | 100.64/98.62 | 100.94/99.05 | 760.6/775.4 | F/F |
| 2 | 91.56/93.06 | 91.92/93.42 | 780.0/781.6 | F/F |
| 3 | 93.82/92.51 | 94.22/92.82 | 770.9/772.9 | F/F |
| 4 | 99.22/103.36 | 99.59/103.76 | 797.6/813.6 | F/F |
| 5 | 109.18/107.19 | 109.52/107.61 | 307.3/273.1 | S/S |
| 6 | 104.35/106.19 | 104.75/106.66 | 314.6/309.9 | S/S |
| 7 | 104.57/106.45 | 104.91/106.78 | 235.5/234.0 | F/F |
| 8 | 108.68/107.86 | 109.13/108.22 | 889.7/870.1 | F/F |
| 9 | 1.33/1.39 | 1.42/1.47 | 138.3/138.3 | S/S |
| 10 | 0.93/0.93 | 1.02/1.02 | 129.8/129.2 | S/S |
| 11 | 119.41/119.26 | 119.96/119.65 | 262.5/262.5 | F/F |
| 12 | 12.50/12.62 | 12.65/12.75 | 222.8/228.8 | F/F |
| 13 | 109.02/110.08 | 109.36/110.43 | 686.1/686.4 | F/F |
| 14 | 10.19/10.39 | 10.34/10.49 | 168.9/172.2 | F/F |
| 15 | 86.11/85.72 | 86.44/86.12 | 314.3/312.1 | S/S |
| 16 | 7.83/7.88 | 7.94/7.99 | 140.9/132.8 | S/S |
| 17 | 84.45/84.63 | 84.82/84.94 | 736.4/730.9 | S/S |
| 18 | 95.57/98.48 | 95.83/98.81 | 517.1/520.3 | S/S |

Case IDs map to these exact fixture paths at the revision above:

1. `c/combinations/Problem05_label40+token_ring.02.cil-1.c`
2. `c/combinations/Problem05_label41+token_ring.01.cil-1.c`
3. `c/combinations/Problem05_label44+token_ring.02.cil-1.c`
4. `c/combinations/Problem05_label47+token_ring.01.cil-1.c`
5. `c/combinations/gcd_1+newton_2_5.i`
6. `c/combinations/gcd_1+newton_3_5.i`
7. `c/combinations/gcd_2+newton_3_7.i`
8. `c/floats-nonlinear/coral-benchmark20.c`
9. `c/hardness/hardness_kloop_100_1loop_file-46.i`
10. `c/hardness/hardness_kloop_50_1loop_file-76.i`
11. `c/hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl.c`
12. `c/neural-networks/log_5_unsafe.c-amalgamation.i`
13. `c/neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation.i`
14. `c/neural-networks/softmax_7_unsafe.c-amalgamation.i`
15. `c/seq-pthread/cs_fib_longer-1.i`
16. `c/hardness/hardness_kloop_100_1loop_file-172.i`
17. `c/nla-digbench-scaling/fermat1-ll_valuebound20.c`
18. `c/uthash-2.0.2/uthash_SFH_test9-2.i`

Follow-up issues: #525, #912. Issue #525 remains open for pointer display
cases, allocation replay and more precise scope/lifetime handling. This
slice adds only explicitly justified heap-copy rows to text output and does
not claim that the whole issue is complete.


## Review: metadata layering and lifetime tradeoff

The debug-record eligibility parser now lives in `ir::debugPointerLocal`.
It retains exactly the former scope, inline, fragment, identifier,
address-space, pointer-width and debug-pointee checks. The walker calls
that helper while retaining its per-function cache, dominance checks,
runtime bindings and invocation identities. This moves 22 parser lines
out of the walker (21 net lines after call-site wrapping); it does not
remove the same complexity from the repository or change accepted rows.

The current lifetime policy remains deliberately conservative: a reached
free, realloc or unknown bodyless effect disables heap aliases for the
whole trace, including earlier rows. The review does not silently weaken
that policy or replace repeated/resumed-callee support. A narrower future
slice could accept only direct local malloc/calloc SSA copies in functions
without calls that may release or obscure them. That could avoid global
invalidation hooks, but would omit argument-mediated copies and lose the
current repeated/resumed-callee positive coverage. It is a different
coverage tradeoff, deferred under #525 rather than implemented here.

All 26 focused counterexample/trace configurations pass after the move,
including both witness cases, repeated invocations, recursive scope,
checkpoint resume, missing bindings and lifetime omissions. The private
#935 integration keeps both the gated named-root update and the heap
pointer trace fields. All 106 combined memtrack, memcleanup and focused
text/witness configurations pass. The only merge conflicts retain both
Frame identities (return address and trace invocation) and combine the
gated root update with the pointer assignment/invalidation block.

# Separate induction obligations for repeated calls (#1413)

The review correction in `2026-12-11-induction-frame-boundaries.md` narrows this initial expansion to preserve verifier frame and call-boundary semantics.

## What needed a single entry

`Walk::entry` rejects a multiply called function containing an outer loop. `anyIteration` makes the header phis and the loop's written state arbitrary, but retains the invocation's invariant SSA values, arguments, pointer roots, object layout and unwritten bytes. This is an overapproximation of iterations of that invocation, not automatically of another call with different inputs or an intervening write. Making only the phis arbitrary cannot justify a property on every entry.

Candidates have the same dependency: `induct` checks each candidate on the entry arrivals before assuming any candidate, then checks preservation from the arbitrary header. Checks are disjoined by candidate and header. A range justified for the first call cannot become a hypothesis for a different call without checking that call's entry too.

The driver accepts only a base case together with every outstanding loop's step (or a fully finished base proof). The bounded base may not yet reach a later call when an earlier loop is long. It cannot justify treating an unseen call's entry as the first call's state. Also, `induct` discards function returns from assumed iterations; simply deleting `enteredOnce` does not supply the missing early exits leading to subsequent calls. The existing sequential-loop proof explicitly checks those early iterations before its arbitrary step.

## Choice: one step per call path

A shared step would need a state covering **all** entries, including arguments, preheader computations, memory roots and layouts, and candidate initiation on every entry. Collecting only entries already reached by the bounded base is insufficient. Building a new arbitrary-function-entry representation would be a larger mechanism than reusing the sequential-loop proof.

Instead, `ir::separateInductionCalls` expands repeated, acyclic direct call paths outside loops with LLVM's `InlineFunction`, only under `--k-induction`. It counts paths in topological order, saturating at two: zero, one and multiple are the only relevant cardinalities, not a resource heuristic. A function containing an outer loop of its own is expanded when it has multiple entries, counting paths through wrappers. A wrapper that only calls such a function is not expanded itself (see the last section), so a loop reached through a repeated wrapper stays entered several times and the step stays unavailable there, as before. A singly entered function stays separate. Calls inside loops retain the existing nested-loop audit and checked unrolling. Recursion and unresolved indirect calls leave the module untouched; failed or mismatched inline sites remain subject to the existing refusal. No new acceptance bypasses `enteredOnce`. Potentially intercepted definitions (`reach_error`, sanitizer/internal helpers, Rust-style mangled symbols and the no-debug string models) are not expanded: their bodies alone do not represent those checks.

Inlining gives each call path different loop-header instructions, while preserving its actual parameters, preceding memory effects, early returns and suffix. The only subsequent passes restore loop-simplify/LCSSA form; no combining pass removes checks. UB assumptions are stripped again after the expansion. This happens before candidates, loop ordering, base walking, step walking and witness generation, so they all see the same program.

For soundness, consider an execution of the original acyclic call graph. Inlining maps each invocation on it to its corresponding copy and preserves its operations and checks. Each outer header copy has one entry in that execution; an arbitrary header covers its later iterations while preserving that entry's invariant inputs. Initiation and preservation of candidates are checked independently for that copy. The sequential proof covers early exits, and later-loop transitions overapproximate the states passed from preceding copies. The driver's conjunction includes every such copy, including the third call: a property accepted for the original function therefore holds on **every entry**, not merely the first. Candidate dependencies still use the existing shared-list restart and completed-base rules, now with distinct headers. Only the concrete base case can report FAILED.

The cost is extra IR and one step per call path. A shared universal step could avoid duplication, but is not needed for this issue. Copied checks can acquire the containing caller's property IDs and function name in diagnostic traces; the original source locations and property conditions remain. The source invariant exporter already rejects inlined locations, so context-specific candidates are not exported as invariants valid at every source invocation. An unreach-call witness probe confirms an empty invariant set.

## Regression checks

`kinduction_three_calls_safe` calls one loop function with three different inputs. Its negations are safe in every call. `kinduction_three_calls_false` uses three calls whose bounded nondeterministic loops increment their inputs; only the third input (`INT_MAX - 4`) overflows, on iteration five. A wrapper probe, `kinduction_call_paths_safe`, checks that a loop reached through a wrapper called three times is still refused by the step (UNKNOWN, as on main). All three use the no-overflow property, incremental BMC and k-induction, on both 32- and 64-bit models. Safe probes change UNKNOWN to SUCCESSFUL (induction at bound one); the false probe stays FAILED (found at base bound seven before, five after; the overflow itself is on iteration five).

Native Clang runs compile all three new C files with `-fsanitize=address,undefined -fno-sanitize-recover=all`, linking a temporary implementation of `__VERIFIER_nondet_int` that returns six ones then a zero, repeatedly. Both safe programs exit zero; the false program reports signed overflow in the third call and exits one. Leak detection is disabled because this sandbox prevents LeakSanitizer's ptrace operation; address and undefined behavior instrumentation remain enabled.

Two old refusal tests are updated: `kinduction_callees_twice_safe` now proves, while `kinduction_callee_twice_false` remains UNKNOWN at its deliberately small bound but now attempts the step. `interval_calls_contexts_safe` is promoted from KNOWNBUG and proves; its false counterpart still fails and expects the two independent candidate intervals instead of their old union.

`kinduction_calls_reach_error_false.ll` has two calls to a defined `reach_error` whose body is a harmless loop. It stays FAILED at the call boundary; an unguarded prototype incorrectly proved it, which motivated the intercepted-call exclusions above. This is an IR test, not a new C program.

## The 72 NoOverflows-Memory tasks

Measurements use the supplied task list and each YAML task's input and data model, `--property-file no-overflow.prp --incremental-bmc --k-induction`, a 60-second wall timeout per complete front-end invocation, at most ten tasks at once, a 4 GiB address-space limit per task, and CPUs 0–19. The baseline is `4efb5fc4bc727758a0f6e8c73dcf082d9fa4fcba`; the same build is copied before editing. TIMEOUT is not a verification answer. No expected-false answer is inferred from it.

This checkout reproduces **four**, rather than the issue's stated five, logs with `k-induction needs one unnested loop, entered once`: `bAnd5`, `xor5`, `bor5` and `reducercommutativity/max`. All four are proved after separation. The complete answer table below records what was actually run.

| Task (relative to sv-benchmarks/c) | Before | After |
|---|---|---|
| array-lopstr16/partial_lesser_bound.yml | SUCCESSFUL | SUCCESSFUL |
| array-lopstr16/break-1.yml | SUCCESSFUL | SUCCESSFUL |
| array-crafted/bAnd5.yml | TIMEOUT | SUCCESSFUL |
| array-tiling/mlceu2.yml | SUCCESSFUL | SUCCESSFUL |
| array-tiling/rew.yml | SUCCESSFUL | SUCCESSFUL |
| array-tiling/rewnif.yml | SUCCESSFUL | SUCCESSFUL |
| array-crafted/xor5.yml | TIMEOUT | SUCCESSFUL |
| reducercommutativity/max.yml | TIMEOUT | SUCCESSFUL |
| array-crafted/bor5.yml | TIMEOUT | SUCCESSFUL |
| array-lopstr16/flag_loopdep.yml | SUCCESSFUL | SUCCESSFUL |
| array-fpi/condn.yml | SUCCESSFUL | SUCCESSFUL |
| array-tiling/rewrev.yml | TIMEOUT | TIMEOUT |
| array-memsafety/openbsd_cstrlen-alloca-1.yml | SUCCESSFUL | SUCCESSFUL |
| array-tiling/pnr2.yml | SUCCESSFUL | SUCCESSFUL |
| array-multidimensional/rev-2-n-u.yml | TIMEOUT | TIMEOUT |
| array-fpi/condnf.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cmemrchr-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| termination-memory-alloca/openbsd_cstrnlen-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cmemchr-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| termination-dietlibc/wcsrchr.yml | SUCCESSFUL | SUCCESSFUL |
| termination-memory-alloca/HarrisLalNoriRajamani-2010SAS-Fig3-alloca.yml | TIMEOUT | TIMEOUT |
| array-memsafety/cstrchr-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-tiling/skippedu.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstrcpy-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstpcpy-alloca-1.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstrncpy-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| termination-dietlibc/strlen.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstrnlen-alloca-1.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/cstrcpy-alloca-1.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstrpbrk-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-tiling/skipped.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/subseq-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/substring-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-lopstr16/base_case.yml | SUCCESSFUL | SUCCESSFUL |
| array-tiling/pnr4.yml | SUCCESSFUL | SUCCESSFUL |
| array-industry-pattern/array_of_struct_ptr_cond_init.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstrncmp-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstrcmp-alloca-1.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstrncat-alloca-2.yml | TIMEOUT | TIMEOUT |
| termination-dietlibc/strspn.yml | SUCCESSFUL | SUCCESSFUL |
| array-tiling/tcpy.yml | TIMEOUT | TIMEOUT |
| array-memsafety/openbsd_cstrcat-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-tiling/pnr3.yml | TIMEOUT | TIMEOUT |
| array-memsafety/cstrcspn-alloca-1.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/selectionsort-alloca-1.yml | TIMEOUT | TIMEOUT |
| termination-memory-alloca/openbsd_cstrcmp-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/cstrcat-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-industry-pattern/array_ptr_single_elem_init-1.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstrcspn-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstrstr-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-tiling/pnr5.yml | TIMEOUT | TIMEOUT |
| termination-dietlibc/strstr.yml | SUCCESSFUL | SUCCESSFUL |
| array-tiling/revcpyswp2.yml | TIMEOUT | TIMEOUT |
| array-memsafety/java_BubbleSort-alloca-1.yml | TIMEOUT | TIMEOUT |
| termination-memory-linkedlists/ll_search-alloca.yml | SUCCESSFUL | SUCCESSFUL |
| termination-memory-linkedlists/ll_search_not_found-alloca.yml | SUCCESSFUL | SUCCESSFUL |
| termination-memory-linkedlists/ll_traverse-alloca.yml | SUCCESSFUL | SUCCESSFUL |
| termination-memory-alloca/java_BubbleSort-alloca-2.yml | TIMEOUT | TIMEOUT |
| ldv-memsafety/memleaks_test17_2-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/cstrspn-alloca-1.yml | SUCCESSFUL | SUCCESSFUL |
| list-ext-properties/test-0504_1.yml | TIMEOUT | TIMEOUT |
| array-tiling/poly1.yml | TIMEOUT | TIMEOUT |
| array-tiling/mlceu.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/cstrlen-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstpncpy-alloca-1.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/openbsd_cstrspn-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/cstrcmp-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |
| termination-dietlibc/strrchr.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety/insertionsort-alloca-1.yml | TIMEOUT | TIMEOUT |
| array-lopstr16/single_elem_safe.yml | SUCCESSFUL | SUCCESSFUL |
| array-memsafety-realloc/array-realloc-2.yml | TIMEOUT | TIMEOUT |
| array-memsafety/cstrpbrk-alloca-2.yml | SUCCESSFUL | SUCCESSFUL |

Totals: 53 SUCCESSFUL / 19 TIMEOUT before, 57 SUCCESSFUL / 15 TIMEOUT after; only the four identified tasks change, and no answer regresses. Both final ctest partitions report `100% tests passed, 0 tests failed out of 2084` (103.64 s odd, 106.35 s even); three existing cases are skipped.

## Final measurement

Against origin/main 4efb5fc4 at 30 s (--incremental-bmc --k-induction, each
task's data model): over all 8,149 no-overflow tasks the expansion proves
reducercommutativity/max and array-crafted bAnd5, bor5 and xor5 in about
0.3 s, which main does not answer; over 1,682 expected-false valid-memsafety
tasks and the 1,198 unreach-call tasks of the Loops and Arrays sets it gives
main's answers. No task changed to a wrong answer. Every other difference
was a task near the limit that gave the same answer in the same time when
both binaries were rerun side by side.

Follow-up issues: none. Recursion, indirect calls and calls inside loops stay outside the expansion, as before.

## Names and interval cost after inlining

Review found two flaws, both fixed. First, after inlining, check ids, trace
steps, witness waypoints and unwinding messages named the caller
(main.assertion.2 where main's build says helper.assertion.2). A location
with an inlinedAt chain is now named by its scope's subprogram, an inlined
loop is numbered among its own copy's loops (also for `--unwindset`), and an
inlined variable's object is named in the callee; code that was not inlined
keeps the LLVM function's name, so main's output is unchanged. One
difference remains: a callee check reached in two copies is two properties
(loop.assertion.2 and .3 in interval_calls_contexts_false.c), where main's
one instruction gives one. Follow-up issues: #1533.

Second, main calling one loop function N times took 0.6 s at N = 100,
3.2 s at 200, 44 s at 500 and over 120 s at 1,000 (main's binary: 0.4 to
1.5 s). The interval analysis made about N passes over the N copies: its
widening thresholds were all of the function's compared constants, so each
copy's loop climbed through every copy's bound one pass at a time; and each
block carried every exit test narrowed before it. Thresholds are now kept
per inlined call, as the callee would see them, and a block drops the
entries no block reachable from it reads (by strongly connected component
order). Seven passes remain, and the same N take 0.7, 0.7, 1.4 and 3.8 s;
the rest of the growth is per-loop analyses over the whole function, such as
recurrence candidates' global steps. Over all kinduction, property_overflow
and interval tests, candidates and verdicts are unchanged; only ids now name
the callee.

Wrappers N deep, each calling the next twice, made 2^N copies: blow10 took
11.5 s and blow12 ran out of memory (main: 3.1 and 4.9 s). Now only a
function with a loop of its own is inlined, never a wrapper that only calls
one, so these make two copies and the step stays unavailable for this
shape, as on main. blow10 takes 1.6 s (main 1.6 s), blow12 7.5 s (main
8.8 s); blow16 runs out of memory in the base case at bound 3 on both
(69 and 53 s). flatN is unaffected by this: 1.1, 1.4 and 3.7 s at N = 100,
500 and 1,000 against main's 0.4, 0.9 and 1.8 s.

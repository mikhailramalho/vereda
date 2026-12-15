# Inner obligations and surviving callee activations (#1789)

The supplied main executable already enumerates repeated outer call paths without
expanding the call graph. A separate static audit nevertheless refused a loop
whose function had both outer and inner calls. The same IR header can represent
both roles. Private volatile stack storage makes a small reproducer survive the
call-expansion whitelist: two calls precede a caller loop that calls the same
function again. A second regression uses just one preceding call, exercising
the unique outer-entry audit as well. Main reports UNKNOWN; activation-aware induction proves safety.

The review-only p02, p04, p14, a03, a04, a05 and a07 sources are not present in
this checkout or at the location recorded by the previous review report. Their
exact verdicts cannot be reproduced. The comparison therefore uses 30 relevant
C programs at both widths, including the six added regressions. This is a
60-task sample, rather than a reconstruction of missing probe sources.

## Activation identity

Keep the existing full call path for selecting an outer induction obligation.
For a top-level callee loop, inspect the suspended callers to distinguish an
inner invocation from an outer invocation. Lexically nested loops remain inner.
Use this classification consistently for dispatch, cuts, summaries, bounded
unrolling and partial-query branches. The unique-entry audit also counts outer paths rather than inner calls,
including calls hidden behind wrappers. The call-graph traversal still audits both
contexts, including recursion, allocation, memory and lifetime restrictions.
No inlining whitelist or memory audit is relaxed. Candidate initiation and preservation remain checked at shared
headers, and all selected outer call paths must prove.

## Retaining complete local obligations

A local inner induction proof covers the first d visits from each incoming
state and an arbitrary visit after d safe predecessors. Its complete obligations
cover every finite run for any d. Consequently, different outer prefix visits
may use different local depths, provided every corresponding obligation is
retained and discharged. A failed local obligation is never an assumption.

Allow an outer checkpoint when every audited inner loop uses such a transition
and the walk is complete. Keep ordinary inner unrollings and partial walks out
of this mechanism. The checkpoint retains checks, constraints, bindings, memory
and trace as before, and now also candidate evidence, candidate check indices,
header dependencies and inner-cut indices. Restoring only checks would leave
indices into the discarded suffix. The driver retains the abstraction policy
with a resumable step so the next bound describes the walk it actually resumes.
Saved metadata is matched by stable candidate identity. The live proposal
family and rejection history are never restored from a checkpoint: an unrelated
candidate edit can legitimately keep this solver alive. The existing
settled-step resumption regression exposed a whole-snapshot restoration error
during development and protects this distinction. Candidate or hypothesis
changes affecting the retained walk continue to invalidate the owning solver.

Only the checked outer prefix is retained in this first implementation. The
arbitrary outer-header walk is rebuilt, including its inner obligations. This
is useful without adding a separate solver or making an assumption about
whether a previous inner query succeeded.

Older local depths can leave an obligation open when current-depth unrolling
would finish. Every inconclusive resumed attempt restores its incoming candidate
family and restarts the ordinary current-bound walk and its existing refinements.
This includes unsupported encodings and deferred nonlinear queries, as well as
solver outcomes. Rejections collected using older local depths do not affect
the fresh proof. This is
an unconditional logical fallback, independent of elapsed time or bound size.
It preserves the proof opportunities of the former bound-by-bound algorithm.
No retained satisfiable query can produce FAILED: only the reachable base does.

The retention regression has a changing outer counter and a reset inner
machine. Its reachable cycle is 0, 5, 1; the unreachable 2, 3, 4 cycle needs three
safe predecessors to exclude. At bounds two and three the step resumes, keeps
older local obligations, and exercises the fresh-walk fallback. Safety proves
at three. Changing the successor of 5 to 2 gives a reachable fifth-visit error.
The mixed-activation twin instead fails in a later inner callee activation.

## Validation

Built with LLVM 23 and Ninja at at most eight jobs. The supplied comparison
executable identifies itself as commit fea558c8; the source checkout identifies
itself as 7f8bbd88. Each verifier run had an address-space limit and a separate
external timeout, with at most two comparison processes. No timing acceptance
criterion was used.

| Binary | SUCCESSFUL | FAILED | UNKNOWN |
| --- | ---: | ---: | ---: |
| Supplied main | 28 | 26 | 6 |
| This change | 32 | 26 | 2 |

Only the two mixed-activation safe programs changed verdict, at both widths. Every
conclusive answer was preserved. All three new FAILED twins fail at both widths.
The retention safe program proves at bound three on both binaries; the new
regression additionally checks resumption at bounds two and three and the
fresh-walk fallback. The sample includes inner bounds, comparisons, memory,
late failures, nested relations, callee-local storage and repeated calls.

All six sources were compiled with Clang 21 ASan+UBSan at both widths, using a
deterministic input tape. LP64 executables ran directly: safe cases exited zero,
and FAILED twins reached the error stub (exit 77), without sanitizer diagnostics.
The LLVM 23 installation lacks the ILP32 sanitizer libraries, so the installed
Clang 21 runtimes were used. Direct ILP32 execution was killed by the sandbox
syscall filter (SIGSYS); under qemu-i386 all six sanitized ILP32 executables
gave the expected results without diagnostics. Native ILP32 execution remains
unverified. Sanitizer runs were exempt from the verifier address-space cap.

The vereda label ran in the requested odd and even halves at six jobs. Each
295-second external guard completed 3,255 of 3,256 tests. Only
summary_count_accumulator remained at each width. Continuations used a
365-second external guard so the existing 300-second per-test timeout could
report normally; both were SKIPPED. No production bound or check was changed.

The raw label results were 6,285 passed, 225 skipped and two failures. Both
failures were native ASan shadow-memory reservations under the inherited
verifier address-space cap: source_invariants and guarded_witness. Their full
scripts passed in isolated CTest reruns with native phases uncapped and the
verifier subprocesses still capped. After these reruns, the unique test totals
are 6,287 passed, 225 skipped and zero failures. Every new regression passed at
both widths. The existing settled-step resumption test also passed unchanged
at both widths. Skips remain validation gaps, rather than safety proofs.

Preliminary interrupted label runs were discarded after their controller left
child test groups active. Those owned jobs were stopped. The final controller
used separate logs and cleaned up its owned test groups after external guards;
only the final runs contribute to the totals above.

## Remaining design

Retaining the arbitrary-header hypothesis chain needs independent local proof
objects, rather than checkpointing a whole outer visit. Such an object must own
its incoming guard, complete short exits, arbitrary header memory and bindings,
checked candidate initiation/preservation, hypothesis back edges, checked visit
and disjoint long exits. An extension replaces the checked frontier with a
hypothesis only after preserving every earlier obligation. Its dependency key
must include the call activation, outer assumptions, candidate family and memory
layout generation. Reusing a term by static header alone is insufficient.

Stateful non-abstracted inner unrollings still rebuild. Allocation on some visits
still requires an exact representation of allocation identities and lifetime
state at arbitrary headers; this change deliberately retains the current audit.
Carry, memory-cell and do-while exit examples need their original sources before
assigning a more specific cause. Conditional global stores and nondeterministic
exit comparisons continue through the ordinary memory and candidate checks.

Follow-up issues: independently retain arbitrary-header inner hypothesis chains; retain non-abstracted inner unrollings; model allocation generations at arbitrary headers; recover and review the missing carry, array, continue, global-store, allocation, nondeterministic-exit and do-while probes; complete direct ILP32 sanitizer validation outside the syscall-restricted sandbox.

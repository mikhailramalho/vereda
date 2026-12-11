# Closed function-pointer objects in the termination view (#1387)

The implementation preserves main's indirect-call lowering. The walker keeps
its original candidate order, every pointer-equality guard, and the unknown
fallback with its original memory effects. The loader's termination preparation
additionally certifies possible targets of a closed object. Only the termination
prover consumes that certificate. This is selected by the requested property,
never by a time limit, solver result, or observed execution.

## Why the first implementation cost more

The reviewed cs_stateful-2 measurement spent 4.357 s solving on main and
18.782 s in the draft; walk time was 0.320 versus 0.396 s. Both walks had
11 checks and 163 symbols. cs_stateful-1 likewise changed primarily in solving
(1.632 versus 5.294 s), with almost identical walk time (0.254 versus 0.261 s).

The IR diff identifies the three dispatches in main through __CS_thread[0],
[1], and [2]. Main tests thread1, thread2, main_thread in that order. Object
collection discovered main_thread, thread2, thread1; the draft reordered the
chain and replaced thread1's last equality with a non-null fallthrough.
Main already has direct branches for all three bodies. This was not an added
body walk replacing havoc: the unknown fallback is not warned about in these
runs, and the check/symbol counts are unchanged. The changed dispatch and merge
order instead make different conditional expressions and SAT search problems.
A logically stronger target fact does not guarantee cheaper bit-vector solving.

Controlled IR substitutions, all run with main's binary, isolate the third
call, __CS_thread[2](0):

| Changed dispatch | Walk seconds | Solve seconds |
| --- | ---: | ---: |
| None | 0.181 | 3.697 |
| Only index 0 | 0.156 | 3.681 |
| Only index 1 | 0.131 | 3.184 |
| Only index 2 | 0.152 | 10.742 |
| All three | 0.213 | 11.978 |
| Only index 2 fallback memory contract | 0.130 | 2.290 |
| Only index 2 target order, retaining equality guards | 0.124 | 7.226 |

These ablations reprocess prepared IR consistently; their relative differences
isolate the dispatch contribution. Target order alone reproduces a substantial
part of the penalty; changing the fallback's effects alone does not. The final
design removes this cause by retaining main's complete dispatch. Under
unreach-call, cs_stateful-1 and cs_stateful-2 produce byte-identical IR to main
apart from the temporary ModuleID path. No solver tuning or workload heuristic
is needed.

## Certificate and soundness

The original #1375 onlyFunctions traversal remains the runtime lowering's
query. An opt-in query reuses the same function, phi, select and direct-call
parameter traversal to inspect loaded objects and their stored values. Null
is admitted within an object's values, not as an arbitrary called SSA value.
Accepted objects contain only a pointer or nested arrays of the same pointer
type. A global needs an accepted initializer and cannot be externally initialized.
A local needs a whole constant memcpy dominating the load, or dominating,
constant-offset pointer stores covering every slot. Uninitialized slots fail.

The address-use graph follows casts and same-object phis/selects and GEPs.
Offsets and variable coefficients must preserve whole pointer-slot boundaries.
It accepts complete pointer stores whose values are functions or null, and
whole, nonvolatile memcpy from an identically typed immutable constant table.
Integer stores, byte stores, memset, memmove, atomics, volatile accesses,
partial/mutable copies, address conversions, saved or returned addresses, and
calls receiving the address fail. The only call exception is the generated
uninitialized marker immediately after an alloca, before its dominating
initialization. Thus no unsupported address use is silently skipped.

The use graph alone does not cover a pointer made from an integer or loaded
elsewhere. A second scan checks every module writer, including stores, memory
intrinsics, atomic operations, writing calls, and unclassified memory writers
such as va_arg. Separate allocations are disjoint. Direct-call parameters,
phis, selects, casts and GEPs can establish disjointness; an unknown or recursive
alias cannot. Inline/module assembly is refused. External pointer arguments
that may alias fail, and external writers that can name a visible global also
fail unless their specified builtin semantics or memory contract rule that out.
Parameter reasoning retains #1375's convention concerning outside callers of
functions whose addresses were never taken. Entry/unknown callers are not trusted.

Consequently every initialized slot always contains a collected function or
null. The original dispatch already tests compatible address-taken functions.
The loader attaches the collected function set to its direct arms and fallback.
The termination prover ignores a direct arm only when its callee is absent from
that set: an unrelated function arm is unreachable, and the unknown fallthrough
can only be null. Actual target bodies and external target declarations still
receive the normal termination analysis. Null has its own safety property and
cannot call back into a program function. The walker ignores these certificates,
so its null behavior and overapproximation remain exactly as on main.

Input certificates are stripped before preparation; input IR cannot assert an
unproved target set. Earlier certified unreachable/null arms also cannot be
writers in the source-level object proof. The membership test is shared by the
loader and termination prover. Certificates are generated only in termination
preparation, and contain function references rather than local SSA metadata.

## Simplification and validation

The alternate dispatch/null lowering, NoCallback and memory-effect rewriting,
null-tracking state, generic property-check exception, and whole-integer-copy
exception were removed. All integer writes are now refused, including a
same-byte-size i63 store. The proof runs before InstCombine, where the required
constant initialization is still a memcpy. Function-valued leaves and stores
reuse #1375 rather than duplicating that analysis. The remaining object code
checks initialization, complete address uses and possible writers; dropping
those checks would lose the no-missed-store guarantee.

Regressions cover local constant tables, runtime globals and locals, incomplete
initialization, address escape, unknown alias writes, bounds, and partial-bit
writes. The global test also has an unrelated address-taken infinite loop,
which must be excluded from the termination view. The IR negative test supplies
a forged certificate, which must be stripped. Native sanitizer checks cover all
new C tests; leak detection is disabled because of the environment restriction.

The final review reruns all 19 termination pairs and 100 reach-safety pairs.
The termination results are 19 UNKNOWN on main versus 17 UNKNOWN, cs_stateful-1
TRUE and flow_funcptr_table TIMEOUT after the change. The 100 reach-safety pairs
have matching categories: each binary gives one TRUE, one FALSE and 98 timeouts,
with no wrong definitive answers. These loaded timeouts do not prove equivalence.

Three paired unreach-call runs give median wall times of 3.320 s main versus
3.386 s revised for cs_stateful-1, and 8.516 versus 8.098 s for cs_stateful-2.
Every repeat gives the expected FALSE and TRUE respectively. The former 3-4x
penalty is gone; the revised runs are in main's timing range.

All 11 focused variants pass. Both complete ctest halves exercised 4,172 cases
with five skips. The loaded second half had one configuration-runner timeout
at its own unchanged 30-second limit; its isolated retry passed in 13.44 s.
The first half and all other second-half cases passed. No code or timeout was
changed for that retry. The updated native global/local variants also pass
ASan/UBSan.
flow_funcptr_table still needs the separate callee nontermination proof: its
required property-file run reaches the 30-second deadline after the unknown-
target obstruction is removed.

Follow-up issues: #1424 (non-termination inside called functions, which flow_funcptr_table needs; PR #1462 covers part of it).

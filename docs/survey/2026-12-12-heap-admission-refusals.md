# Heap admission after the private-heap induction milestone (#1670)

## Coverage argument

The retained-generation projection still bounds historical identities by header
pointer phis and fixed pointer slots. This change adds no source of heap
identities and keeps historical link loads, pointer/integer conversions,
non-null address observations, realloc, pointer copies, nested heap loops,
callee heaps and historical memory properties outside that projection.

Bodyless `__VERIFIER_assume`, `assert`, `__VERIFIER_assert`, libc assertion
failure entries, `__VERIFIER_error`, `exit` and `_Exit` use the ordinary walker
semantics. Their argument-producing instructions remain audited. Conditions
restrict paths or emit checks; failure and exit end paths as the selected
property specifies. They neither create identities nor mutate memory. The
assertion-failure strings are ignored diagnostic arguments, so their constant
addresses need no heap roots. Defined bodies and operand bundles remain
refused. The internal `__vereda_uninitialised` marker is a walker no-op.

Constant scalar stack objects allocated in the entry block exist before the
header. Integer accesses at constant offsets cannot retain heap provenance.
Havoc their entire contents at the header: the product of all byte valuations
with the previous heap-root choices includes every reachable header state,
including correlations that the product forgets. Apply the same argument to
mutable scalar globals and arrays. Refuse pointer-bearing declared storage
and a global used both for scalar access and pointer slots, including through
type punning. This prevents scalar havoc from erasing pointer provenance.
Pointer-bearing stack slots, escaping stack addresses and dynamic offsets
remain refused.

Heap writes still require a dominating non-null branch, rather than merely
an assumption. Only lifetime markers outside the loop are admitted, so stack
lifetime is unchanged between headers. Constant-sized allocations executed inside a loop
still need a separate proof about historical stack generations. Scalar array
initialization lowered to memcpy also remains outside this access audit.

## Regression evidence

Each pair runs with the unreach-call property at both widths. The safe cases
need induction; each failing twin plants 9 on the fourth iteration and reaches
`reach_error` in a later iteration. Assertion conditions use an independent
input, allowing either path termination or continuation before the explicit
reachability check; libc assertion failure is not itself the unreach-call
target. The array twins keep their counter in storage: retaining entry bytes
at the header would incorrectly prove their failing cases. No undefined
helper supplies test behavior.

| Pair suffix | Shape |
| --- | --- |
| assume | Integer assumption on an independent input |
| assert | libc assertion with diagnostic string arguments |
| verifier_assert | Verifier assertion |
| plain_assert | Bodyless one-argument assertion |
| exit | Path termination by exit |
| underscore_exit | Path termination by _Exit |
| stack | Constant-size entry stack array with scalar contents |
| global | Mutable global array with scalar contents |

All eight safe twins changed from UNKNOWN to SUCCESSFUL by induction at
both widths; all eight failing twins retained FAILED and gained step
availability. The before build is unmodified `759f529f6`. All 32 focused
runs pass. Clang 21 ASan/UBSan builds succeed at both widths. Native LP64
and emulated i386 each give eight clean exits and eight explicit reach-error
exits, without sanitizer diagnostics. Direct i386 execution receives SIGSYS;
it could not be verified natively. LeakSanitizer is disabled.

## Samples and first refusals

Reproduced the 100-task `random.Random(1591)` draw from 1,001 sorted TRUE
LDV unreach-call YAMLs and all 120 census ledger entries, using benchmark
revision `eb5dbd4c2173`; all 100 LDV positions match the earlier ledger.
Retain duplicate drivers with distinct YAMLs. Use Clang 23, each YAML's width, unreach-call,
incremental BMC and k-induction, two processes on ten cores. Deadlines include
compilation: 20 seconds for the first-refusal baseline, 60 seconds
for the changed build and the unanswered baseline tasks. Reuse the 98 baseline
proofs that already finished within 20 seconds; extend its other 122 runs to
60 seconds for the answer comparison. No diagnostic before a deadline
implies no admission claim. The census's SFC entry currently declares only a false def-behavior
property; retain that named input and the survey's unreach-call property,
whose expected result its YAML does not state.

The comparison binary `5d1c93fda` predates heap admission in `615708401`.
Its first printed refusals, including tasks later proved in the base, are:

| First refusal | LDV | Census |
| --- | ---: | ---: |
| External malloc | 27 | 14 |
| External calloc | 10 | 1 |
| External free | 5 | 1 |
| Stack allocation in loop or callee | 6 | 1 |
| Foreign callee pointer write | 6 | 0 |
| Recursion | 1 | 5 |
| Null or outside write base | 1 | 0 |
| Varying pointer slot | 0 | 1 |
| Pointer-bearing write object | 0 | 1 |
| Entry/loop shape | 0 | 1 |
| No refusal observed | 44 | 95 |

To measure the actual heap audit, also built `759f529f6` with diagnostic-only
labels, without changing its admission rules. Run the same 220 tasks with a
20-second ceiling, stopping after the first refusal when possible. Five cases
that did not reach the audit within 20 seconds were checked again at 60
seconds. All 63 first heap barriers match the changed build at 60 seconds:

| Heap audit barrier | LDV | Census |
| --- | ---: | ---: |
| Observable heap address reuse | 31 | 3 |
| Unconstrained pointer input | 16 | 0 |
| Zero or several entry loops | 0 | 13 |

The pointer input is `__VERIFIER_nondet_uninitialised.ptr`. These barriers
precede the control-call relaxations in this sample. Address reuse
needs lifetime/address relationships beyond the current projection; pointer
inputs need closure over arbitrary identities and offsets; other entry-loop
shapes need new context proofs. None can simply be dropped from this header
model. The new admission therefore has direct regression gains but does not
remove these sampled first barriers.

## Comparison and suite

| Sample | Main answers | Changed answers | Gained | Lost | Main common seconds | Changed common seconds |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| LDV | 30 | 30 | 0 | 0 | 6.924 | 7.250 |
| Census | 70 | 70 | 0 | 0 | 142.239 | 133.687 |

Both binaries time out on the other 70 LDV and 50 census tasks. Neither
returns FAILED or UNKNOWN. No answer is lost or disagrees with a stated
expected verdict. Times include compilation and different machine loads;
they are local guides. Census rows 27 (gcd_1+newton_2_4) and 41 (Haystacks-08)
exceed 20 seconds in both binaries and prove in the base at 60 seconds.
They are deadline effects, not heap gains.

The first printed refusal's operation is unchanged on all 220 tasks at the
matched deadline. Forty-seven LDV and sixteen census allocator/release
messages gain an audit reason. The unchanged-admission controls confirm
that none of those 63 underlying barriers moves. No sampled header gains
heap admission; the safe regression twins establish the new admission.

The vereda label passed in two halves: 2,663 tests each, five existing skips
per half, no failures, 166.36 and 184.70 seconds. The final control and array
fixtures also pass all 32 focused runs.

Remaining shapes: historical link traversal and callee heaps (#1670), historical memory properties (#1650), arbitrary pointer inputs, nested heap loops, dynamic allocation sizes, realloc, pointer copies, observable addresses, pointer-bearing stack slots, scalar memory copies, heap writes guarded by assumptions, and stack generations allocated inside loops.

Follow-up issues: #1690 (address reuse, pointer inputs, entry loops and the remaining shapes), #1650.

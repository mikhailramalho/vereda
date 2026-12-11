# Bodyless calls in the induction step (#1408)

The supplied `ldv34.txt` contains 400 tasks, despite the issue's earlier
34-task measurement. Both measurements here use all 400 entries, their `.i`
inputs, `unreach-call.prp`, `--incremental-bmc --k-induction`, LP64, a hard
30-second limit per task and at most ten concurrent tasks. All processes
inherit CPUs 40–59. The old-name comments in all 400 YAML files identify
true-unreach-call tasks; their current YAML property is def-behavior, so its
false expected verdict is not the expected result for this experiment.

## Which effects the existing step can represent

The base case's bodyless-call summary is a transition from a particular
memory state. It returns an unconstrained result and havocs writable argument
objects and, where attributes permit, objects reachable through stored
pointers, declared external globals, outside memory and errno. This is not
by itself an arbitrary loop-header state: writes from earlier iterations
must also be included. Removing the call-audit refusal alone would preserve
entry values in that state and could prove a false property.

This change admits generic bodyless calls with LLVM memory-readonly effects,
and calls whose pointer arguments cannot reach mutable memory: scalar
arguments, null pointers, and pointers into constant data arrays or vectors.
This is the closed-world model the base case already uses for bodyless calls:
a scalar can carry an address, and external code can write the program's
globals or call it back, but Vereda assumes it does not (ESBMC and CBMC make
the same assumption). kinduction_external_closed_world.c records the cases;
#1526 tracks a model without these assumptions. Constant
data contains no pointer provenance, so there is no mutable transitive
argument closure. A constant global containing a pointer is deliberately
excluded. Ordinary calls and function-pointer lowering's unknown-target
fallback use the same rule. Allocators, free, realloc, intrinsics and special
model helpers do not become generic calls under this rule, even if their
declarations carry readonly attributes.

Readonly calls change no modeled memory, and their result is fresh on every
execution. The other admitted calls use the existing formatted-I/O external
header havoc: declared external globals, their reachable objects, outside
memory and errno. This conservatively includes effects even if attributes
would narrow them. The existing extended-loop validation remains in force:
loop stores must be scalar, mapped roots must be placeable, loaded pointer
slots must remain unchanged, and allocation, lifetime changes and recursion
are rejected. This is the same external-state policy already used for printf
and scanf, rather than a second call model. Uninitialized-read checking
refuses this external-havoc path because a conditional call must not mark
every header byte initialized.
The arbitrary header also marks the locale unknown: a generic call from an
earlier iteration can have changed it before this iteration reaches a call.
Generic external havoc also requires a structural check on stored values:
integer-typed loads and pointer-to-integer arithmetic can carry provenance,
so scalar type alone does not prove the absence of new pointer edges. Stores
must derive from literal scalars and SSA operations on those; potential
provenance copies and atomic updates conservatively refuse this new path.

## Remaining boundary

A generic call with a writable pointer argument is still refused. Its
call-time reachable-object closure depends on the memory at that call. An
arbitrary header must cover pointer provenance and edges established by any
number of earlier calls; plain byte havoc of the initial argument object is
insufficient. Existing scalar-root validation rejects objects holding
pointers, while `havocCall` is a concrete-state transition, not a general
arbitrary-header closure. Supporting these calls needs that additional
mechanism and proof, including captured roots and changing pointer slots.
The Linux HID fallback calls inspected in prepared IR take a mutable device
pointer and remain on this boundary. This change therefore does not claim
to close the whole writable-pointer portion of #1408.

Allocation remains refused. Its changing set of objects, object sizes and
liveness is the separate design in #1440.

## Regression evidence

Four C tests use only verifier nondeterminism, lowered function-pointer
calls and reach_error under the property file. Native-only definitions
provide real callbacks and a terminating nondeterministic schedule; they do
not replace an undefined ordinary function in the verifier input.

* `kinduction_external_safe`: ignored callback result and a two-state loop.
  Baseline UNKNOWN; changed verifier proves by induction.
* `kinduction_external_constant_safe`: the same proof with a constant byte
  string and a null argument. Baseline UNKNOWN; changed verifier proves.
* `kinduction_external_false`: a callback can change a declared external
  scalar even without pointer arguments. Both versions fail at iteration 13;
  the changed verifier must actually solve the inductive steps, rather than
  refuse them. The native trap definition of reach_error is excluded from
  verifier input so it cannot supply an unrelated loop-write refusal.
* `kinduction_external_pointer_false`: a callback writes a passed local.
  The step remains refused and both versions fail at iteration 13.

All four run in 32 and 64 bits. Their native Clang builds use address and
undefined-behavior sanitizers: the safe examples exit zero and the false
examples execute reach_error's trap (exit 132). Leak detection is disabled
because the sandbox disallows LeakSanitizer's ptrace operation; address and
undefined-behavior instrumentation remain enabled. The loop-write unit test
also checks pointer-free, null, readonly-pointer and refused writable-pointer
calls, and allocation exclusion despite memory(none).

The existing transition unit tests now expect scalar external and readonly
calls to be supported. The existing unknown-printf-format regression remains
UNKNOWN: its call has no mutable pointer arguments, but its load-derived
global store fails the new provenance check. Its diagnostic expectation was
updated accordingly; its native sanitizer run exits zero (with the known
unsupported printf-format interceptor warning).

Before and after each give 143 SUCCESSFUL, 253 hard timeouts, 4 UNKNOWN and
no FAILED answers. All 400 task verdicts are unchanged; no wrong answer was
observed against the true-unreach-call labels. This subset adds no LDV proof.
The four UNKNOWN tasks have unsupported memory-writing assembly (two) or
unsupported large partial fills (two). First external-call refusals are:

| Function | Before | After |
| --- | ---: | ---: |
| malloc | 90 | 91 |
| calloc | 1 | 2 |
| free | 6 | 6 |
| __vereda_unknown_target | 4 | 3 |
| __vereda_unknown_target.1 | 3 | 3 |
| Total tasks | 104 | 105 |

This counts each task's first refusal, rather than every external call in
the source. Thirteen early baseline logs lacked the diagnostic name; reruns
with the diagnostic-only change supplied it without changing original
verdict and timeout counts. The allocation calls change the set or liveness
of objects; unknown-target callbacks can write reachable argument memory
and external state as described above.
`input--misc--pcspkr` moves from `__vereda_unknown_target()` (zero arguments
in prepared IR) to calloc: its call is admitted but allocation remains
refused. The extra malloc refusal is `mtd--maps--intel_vr_nor`: its baseline
deadline expired during the first solve, while the after run reached the
call audit. Both tasks time out in both runs. These single measurements
overlap build or ctest work, so the extra observed refusal is deadline
censoring, not evidence of an allocation-policy or performance change.

The complete vereda suite passes after updating the old refusal expectations:
`100% tests passed, 0 tests failed out of 2085` for `-I 1,,2` (130.41 seconds),
and `100% tests passed, 0 tests failed out of 2084` for `-I 2,,2` (174.33 seconds).
That is 4,164 passing entries and five existing skips. The initial odd half
had two stale-expectation failures; both passed focused reruns and then a
complete odd-half rerun. Each half used the requested 295-second limit and
16 ctest jobs. The final new C-test edits have another focused eight-entry run.

Follow-up issues: #1440 (allocation and release in the loop); #1408 (an arbitrary-header reachability and provenance closure for writable pointer arguments, and initialization flags for conditional external calls).

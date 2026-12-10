# k-induction: private locals of functions called from the loop

2026-12-10. Part of #1373.

## The refusal

`Walk::inductionCalls` audits the entry function and every direct callee before
the inductive step walks. Any alloca in the loop, or in a function called from
it, gave `k-induction with allocation in the loop or its calls`. The check dates
from the first k-induction commit (#1044, 2026-12-07-k-induction.md). The
`__vereda_check_*` helpers were later admitted on the strength of it: object
sizes and liveness stay fixed across the arbitrary pre-state
(2026-12-07-induction-pointer-checks.md, #1108).

On 34 tasks of ldv-linux-3.4-simple that ESBMC proves, it was the first refusal
of 20.

## What the step's header state is

`Walk::induct` takes the memory state of the first arrival at the loop header
and `anyIteration` replaces only the header phis and the bytes of the objects
`analysis::loopWrites` says the loop may write. The set of objects, their
sizes, their liveness and their addresses are the entry arrival's.

## Why an object made inside an iteration is a problem

1. After some real iterations the header state holds every object they made,
   dead or alive. The step's header state has none. A later check on a pointer
   to one (dereference, free, same object, expired local) would see no such
   object.
2. `anyIteration` havocs by object. An object that does not exist at the entry
   arrival has no bytes to havoc.
3. A walk gives each visit of an alloca a new object with an address apart
   from every object it knows, dead ones too. A real run puts the next call's
   local in the slot of the last one. So an integer made from a local's address
   and kept across iterations can equal a later local's address in a run and
   never in the step.
4. An alloca in a loop block, or a dynamic one, makes a new live object on
   every execution, until the function returns.
5. A block-scoped local of the loop's own function is one object of the header
   state whose liveness changes in the loop; the pre-state keeps the entry
   arrival's liveness.

## What is admitted

A static alloca of a function called from the loop, when LLVM's capture
tracking reports no captured component with returns counted: no store of the
address, no return of it, no capturing call argument, no cast to an integer. It
is made after the header state and dies at the return, and no later header
state can name it or hold a number made from its address, so points 1 to 3 do
not apply. Its `llvm.lifetime` markers change that object only, and are
admitted with it, in the audit and in the loop write analysis (which already
asked the same capture proof of callee locals in its extended mode, and still
does). The `__vereda_uninitialised` marker ir puts after a local array is a
no-op to the walk and is admitted too; without it every callee with a local
array was refused as an external call.

Still refused: dynamic allocas, allocas of the loop's own function in the loop,
lifetime markers of the loop function's locals (point 5), captured callee
locals.

## The capture test is needed

`kinduction_callee_local_address_false.c` leaves the local's address in an
integer global and compares the next call's local with it. Natively the two
are equal and `reach_error` is reached on the second iteration. A build with
the capture test switched off reports `Proved by k-induction at bound 1`; the
real one refuses the step and answers UNKNOWN. Escapes through a stored or
returned pointer (a global, a heap cell, a pointer phi) were each refused by
another gate first (the write analysis or the pointer phi placement), so they
do not isolate the test; `kinduction_callee_local_escape_false.c` keeps one of
them.

Bounded model checking does not find this error either, for the same reason
(point 3): no walk reuses a dead local's address.

## Measurements

34 tasks of ldv-linux-3.4-simple (unreach-call, expected true, proved by
ESBMC), `--incremental-bmc --k-induction`, main machine, two at a time. No task
gets a verdict in 60 s before or after; the table counts the reason the step
gives for being unavailable.

| Step unavailable because | Before | After |
|---|---|---|
| allocation in the loop or its calls | 20 | 12 |
| an external call in the loop | 9 | 14 |
| writing through a foreign callee pointer | 1 | 4 |
| an indirect call | 2 | 2 |
| a loop write through an integer-derived pointer | 1 | 1 |
| no message before the limit | 1 | 1 |

With the refusal switched off, the audit meets 21 allocas in loop callees
before another refusal ends it, over the 34 tasks:

| Capture found | Allocas |
|---|---|
| none (admitted) | 10 |
| cast to an integer (`ptrtoint`; CIL does pointer arithmetic on integers) | 9 |
| stored into another local | 2 |

One of the nine is also passed to a callee that captures it.

## Not done

Locals captured only through an integer cast whose result stays in the call
(`(char *)((unsigned long)buf + 1)`), external calls in the loop, block-scoped
locals of the loop's own function. Whether Vereda should model the reuse of a
dead local's address at all (point 3, which bounded checking misses as well) is
open.

Follow-up issues: external calls in the loop and locals captured through an
integer cast are filed under #1373.

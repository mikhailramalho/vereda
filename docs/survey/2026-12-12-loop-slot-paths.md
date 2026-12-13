# Loop havoc through chains of pointer slots (#916)

The original refusal has narrowed since #363. An invariant pointer argument,
allocation result or saved load can already name a scalar destination.
A single load can also work through a fixed slot. But the write in
`*link->box->value = i` can still fail before the walker sees the heap
object. The slot address is computed inside the loop, or the callee that
computes it has no binding in the header frame.

## Constructing the write set

After mapping formals through the direct call graph, resolve slot addresses
in the loop and in callees by the same rules. Record a header binding and
an ordered list of offsets and pointer loads. Include every call site and
every acyclic phi or select arm. A pointer loaded before the loop uses its
saved SSA binding even if its original slot has since changed. A load made
by the iteration must be simple. A runtime pointer supplies no static byte
bound for integer address arithmetic, so it cannot justify a pointer to
integer round trip.

At the header, follow each path on copies of the entry memory. Split a
choice of objects with its corresponding offsets. Only invariant facts or
the entry guard can exclude an arm. Reject integer address decoders before
splitting, since their leaves can look like ordinary object IDs. Record
every intermediate slot and feed all final values to the existing write
planner. It deduplicates aliases and havocs the entire scalar objects.
An intermediate box is read, not automatically a destination.

The proof is by induction on the links. The first address comes from a
current, dominating binding or a global. Each recorded slot must be outside
the planned writes and must still read the same full pointer, including
provenance, after all effects. Thus the next link can only reach an address
already considered. Checking the completed plan also covers aliases through
field storage and external effects. The speculative reads bind no SSA
values. The iteration still executes its own loads and checks. Failed
proofs retain the unwinding obligation or decline the inductive step.

## Regression checks

Both widths exercise a callee following two nonzero field offsets through
a choice of boxes. One arm points to a heap counter, the other to a stack
counter. Both saturate at three. Lowering the heap assertion to two gives
a concrete violation on the third update. A separate termination example
computes the addresses inside the counted loop with an argument as its
root. A non-affine helper keeps the walk active.

On both -m32 and -m64 the safe tests go from UNKNOWN to SUCCESSFUL.
The twin stays FAILED. Clang ASan and UBSan runs covered both box choices.
The host blocked native 32-bit syscalls, so those executables ran under
qemu-i386. The 64-bit runs were native. The analysis unit covers saved
bindings, nested loads, mapping formals, and rejection of a variable index
and a volatile link.

## Verdict comparison

The reference binary was d7e67cdc8 and the worktree started at 4994580bc.
Both ran through the same front end. All 34 existing RUN lines in the
k-induction slot tests agreed, with 12 SUCCESSFUL, 4 FAILED and 18 UNKNOWN.

The sample was reconstructed from the Git objects of sv-benchmarks
55691fce. I used the Termination category rules and an IR-only classifier
built from the #363 merge (0a45a5c08), after its inclusive-bound rewrite.
Of 2,634 tasks, 414 had both kinds of loop. The first classification with
current library models marked 46 mixed tasks as having unseen control flow.
Rechecking those with the #363 models restored 11 expected-false LP64
tasks. Excluding the remaining 35 leaves 379, matching the earlier census
with 308 expected true and 71 expected false, 251 ILP32 and 128 LP64.

The paired runs used each task's source, data model and termination
property, incremental BMC and a maximum k of three. This exercises the
arbitrary iteration at low bounds. The results are bounded comparisons
and do not estimate the number solved at the benchmark limit. Each
invocation had an 8 GiB address-space cap and a 12-second external limit.

After retrying killed runs one at a time, both binaries produced the
following totals.

| Expected | SUCCESSFUL | FAILED | UNKNOWN | Cutoff |
| --- | ---: | ---: | ---: | ---: |
| true | 66 | 0 | 229 | 13 |
| false | 0 | 1 | 44 | 26 |

The same 67 tasks received definitive answers. The only FAILED case was
`termination-restricted-15/NO_01.yml`. Two expected-true uthash tasks
exchanged UNKNOWN and cutoff, JEN and SFH nondet test2-1. Isolated
rechecks with more time gave UNKNOWN on both binaries for both. No wrong or
lost answer was observed. This sample shows neither a benchmark gain nor
evidence that all 37 original refusals have disappeared.

Follow-up issues: bound varying slot indices, prove stability of mutable links, and preserve provenance when havocing pointer-bearing objects (#377).

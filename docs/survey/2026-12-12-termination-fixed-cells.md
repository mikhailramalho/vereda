# Guarded termination with several private memory cells (#964)

The December 5 rejection no longer reproduces as described. The December 6
memory-assumption change already runs SCEV on a weakened copy with trusted
assumptions and retained memory. December 7 added promotion of direct
private cells and peeling for loops accessing a single fixed address.

One remaining case has an even unsigned limit stored in a[0] after an
early return on odd inputs. Starting at zero, a[1] advances by two until
it equals a[0]. The limit is reachable in exactly n/2 steps without wrap.
Main returns UNKNOWN at unwind 1. The GEP prevents direct promotion, the
two addresses prevent single-cell forwarding, and SCEV sees loads instead
of the original guarded value and an induction variable.

## Proof

On another clone of the weakened module, inspect all uses of each static
stack allocation in address space zero, following constant GEPs. Accept
only in-bounds offsets, simple accesses of one whole-byte integer type,
the preservation marker and lifetime intrinsics. Reject the object on
any escape, variable index or unsupported use. For width w in bytes, all
offsets must be multiples of w. Thus equal offsets denote the same bytes
even through different GEPs, and distinct cells cannot overlap.

For each promoted offset require a store dominating every load. Every
lifetime start must dominate that store and no lifetime end may reach a
load. This excludes reads of stale or uninitialized values. Redirect the
cell's loads and stores to a fresh slot and use mem2reg to construct its
SSA value at control-flow joins. Other cells remain in memory. No path
is deleted based on the validity of a memory access.

Check constant operands for undef and poison before and after promotion,
check IR validity, and preserve assumption provenance across cloning.
A fresh prover must bound every reachable loop and pass the call audit.
The original IR and previous proof attempts are independent of this one.
The integer-only gate still protects SimplifyCFG and InstCombine.

## Verdicts

Both -m32 and -m64 change from UNKNOWN to TRUE on the guarded pair.
A byte store resetting the counter keeps the local version UNKNOWN
(failed unwinding assertion). A static-array control gives a concrete
FALSE_TERMINATION on both binaries. With n = 100 the sanitizer builds
exit normally for the finite test and keep running until stopped for
the resets. The sandbox rejected native i386 execution with SIGSYS,
so the i386 binaries ran under qemu-i386. LP64 ran natively.

The historical 118-task selection has no manifest in this checkout.
For a reproducible comparison with d7e67cdc8, take the lexicographically
first YAML files specifying termination in each directory below, using
their declared data models, --property termination and --unwind 1.

| Directory | Tasks |
| --- | ---: |
| termination-memory-state | 8 |
| termination-input-range-memory | 7 |
| termination-memory-alloca | 15 |
| termination-15 | 10 |
| termination-memory-linkedlists | 10 |
| uthash-2.0.2 | 10 |

The verdicts agree on all 60 pairs. Of 44 expected true, 13 are TRUE
and 31 UNKNOWN. All 16 expected false remain UNKNOWN. This sample shows
no corpus gain or loss. The new proof covers private fixed cells. It
cannot establish disjointness for arbitrary indices or escaped pointers.

Follow-up issues: prove disjointness for variable indices and escaped heap cells.

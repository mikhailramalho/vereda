# Initialization in concurrent proofs and shared memory

Compared with 47bbd4a0c using the LLVM 23 frontend, Bitwuzla and an
optimized (-O1) build. The regression examples run on both ILP32 and LP64.

## What changed

The protocol proof tracks mutex owners. A free mutex does not establish
that initialization happens before uses in another thread. Once a thread
has been created, defer mutex initialization to the SC lifecycle checks,
as for conditions. The proof retains its child identities after joins, so
this also defers initialization after a join. Both invariant proofs assume
the IR global initializers. Decline both proofs for module assembly,
global constructors or destructors, externally initialized data and TLS.

On shared storage the worker's initial memory can both miss a prior store
and omit an uninitialized object's shadow. Use the SC access clocks for
lifetime and bounds checks when pointer checks are enabled. With
`--ub-uninit-check`, carry one initialization bit per event byte. Attach
it after provenance decoding and before read-from selection, so a read
cannot obtain a byte from one writer and its shadow from another. An RMW
checks the input shadow. A failed compare-exchange preserves it. A byte
copy forwards the source shadow. Private memory retains its local checks.

Preserve synchronization layout metadata for the standalone ledger too.
The linked mutex initializer already supplies its extent. A heap condition
variable can instead need debug type information from before optimization.

## Measurements

| LP64 example | Main | Change |
| --- | --- | --- |
| Atomic add immediately after a shared store | FAILED, 13 ms | SUCCESSFUL, 34 ms |
| Compare-exchange immediately after a shared store | FAILED, 14 ms | SUCCESSFUL, 36 ms |
| Worker atomic add without initialization | SUCCESSFUL, 20 ms | FAILED, 22 ms |
| Concurrent initializers of the same mutex | Protocol TRUE | SC UNKNOWN |
| Open worker loop with module assembly | Invariant TRUE | UNKNOWN at k=3 |
| Standalone heap condition with mutex | UNKNOWN | TRUE |
| Same condition in one byte of storage | UNKNOWN | UNKNOWN |

The initialized examples test the creating thread before the spawn.
The worker checks read from the same storage. One-byte initialization
of a four-byte atomic still fails, as does an out-of-bounds worker store.

A local integration build with #2771 at 9af4f73d7 passed the 16 new
regressions and all 10 standalone condition tests. That change also
selects the ledger for condition-only programs. With both changes a
condition-only heap example succeeds at its declared size and returns
UNKNOWN when allocated one byte.

Follow-up issues: none.

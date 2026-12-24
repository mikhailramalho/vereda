# Property-directed clauses for parallel induction

Heap has enough interacting registers that examining its reachable states
directly is expensive. Instead, after an inconclusive first step, take the
register image, back edge and reach-error conditions from that step. The
producer currently handles one header with one entry valuation and one
transition over integer PHIs. Unsupported operations decline the proposal.
A fresh input in place of an unconstrained leaf can lose precision.

## Search and checking

A private IC3 worker starts with the concrete entry, removes jointly
constant coordinates, and learns clauses over register slices. A bad cube
at the frontier creates a backward obligation. If the preceding frame
cannot enter it, try deleting literals under the same predecessor test
while still excluding the entry. Push each clause through later frames
until the first failed check. Adjacent equal frames give a proposal that
includes the jointly constant bits. Reaching the initial state abandons
the proposal. In particular this search cannot report a bug.

The main thread builds the SAT circuit before launching the worker.
Neither LLVM nor the walk solver is shared. The packaged camada library
already links CaDiCaL in our build. CMake checks for its static library and
links a probe for the public C API subset before enabling this producer.
Other configurations continue with the normal step. The private incremental
solver uses assumptions for frames and a one-query exclusion clause for a
relative induction check. A stop token reaches the SAT termination callback.

Only an unsuccessful regular step polls for a proposal. If one is ready,
the driver constructs a single conjunction over the original header PHIs.
A fresh depth-one walk checks initiation, preservation and safety with
the ordinary verifier, retaining the completed base prefix. A wrong
proposal can fail those checks like any other candidate.

## Scheduling

Running IC3 to completion before continuing induction delayed easy proofs.
Use the existing parallel induction mode only. Its step process can now use
one additional CPU, sharing the step process memory allowance. The base
and regular step continue independently. A winning base terminates the
process as usual. When the regular step wins, worker destruction requests
cancellation and joins before freeing the private solver. There is no
elapsed-time or frame threshold.

## Measurements

Release build at 1b2a7ea39, LLVM 23, Bitwuzla, LP64. Run the btor2c-lazyMod
sources from hardware-verification-bv with --property unreach-call and
--k-induction-parallel. The 90 second wall limit was external to Vereda.
Times are verifier totals on a shared machine. The regular step reached
different bounds before polling across runs, so peak memory also varied.

| Task | Main | With clause proposals | Peak memory with proposals |
| --- | --- | --- | --- |
| Heap | timeout | TRUE, 39.93 and 41.15 s | 171–219 MB |
| resistance.2.prop3-back-serstep | timeout | TRUE, 6.47 and 7.95 s | 125–181 MB |

In each case the final inductive step held at depth one. On Heap alone,
sequential induction exceeded 90 s and sequential --simple-path proved it
in 43.39 s at 204 MB. The two modes use different amounts of CPU.

The unsafe anderson.3.prop1-back-serstep, collision.2.prop1-back-serstep
and arbitrated_top_n5_w8_d16_e0 cases still returned FALSE. The last one
varied enough to warrant a simultaneous rerun, which returned FALSE in
35.84 s on main and 33.45 s with clause proposals.

All 55 registered runs of tests using parallel induction passed. A unit
test exhaustively checks the proposed clauses over all 64 states of a
two-register system. It checks the entry, transition closure and exclusion
of the bad state, then abandons another worker to exercise cancellation.
The producer translation unit also compiled with the SAT interface disabled.

Taking every 26th sorted btor2c-lazyMod C file gave 47 controls. With
--max-k-step 4 and an external 30 s limit, both builds returned the same
10 TRUE, one FALSE, 30 UNKNOWN and six timeouts. Concurrent work has a
CPU cost even when it finds no invariant. In a paired four-bound rerun
of bridge.2.prop1-back-serstep user CPU time grew from 1.32 to 2.86 s,
and on gear.2.prop4-back-serstep from 1.11 to 2.49 s. Both remained
UNKNOWN. A busy host made short wall-time comparisons noisy.

Follow-up issues: none.

# Numeric pthread arguments in the sequentially consistent walk

The four thread-join-binomial tasks in the 24 December run (51510907550)
all stopped at bound one with an invalid shared pointer escape. The worker
gets its index through a void pointer. The numeric value of that index can
coincide with a private address in the chosen layout. The walker required
the object at that address to be publishable twice, once for the worker
argument and once for the conversion back to an integer.

The static race proof already follows numbers through pointer PHIs,
selects, direct calls, returns and known pthread creates. Share this
analysis with the walker. Before walking a worker, follow every source
and use of its parameter, including other callers of the same function.
Only cache a successful traversal after the whole flow passes. A by-value
parameter implies a read, so reject it too. An unknown caller, an address
source, a dereference or a pointer store keeps the ordinary admission
checks. This leaves the integer value unchanged and keeps checks on memory
accesses made with it.

The safe round trip and the race through a decoding helper both stopped
with the escape refusal on main at both widths. The revised walk proves
the round trip and reports the race. Two controls check that a worker
which also dereferences its argument, or receives a real address from
another create, retains the refusal.

## Benchmark comparison

Release build against afaba9eb4, LLVM 23.1.6, Bitwuzla 0.11.1. I used
vereda-wrapper.py with the no-data-race property, ILP32, incremental BMC
and k-induction. Threaded cases run bounded SC. The 240 second limit is
only for these measurements. The tasks ran in parallel with tests.

| Task under pthread-race-challenges | Main | Revised walk |
| --- | --- | --- |
| thread-join-binomial-race-3 | UNKNOWN at k=1 | FALSE_DATARACE at k=3 in 46.78 s |
| thread-join-binomial-race | UNKNOWN at k=1 | UNKNOWN at k=3 in 32.29 s, shared heap admission |
| thread-join-binomial-race-2 | UNKNOWN at k=1 | Timed out at k=7 after 240 s |
| thread-join-binomial | UNKNOWN at k=1 | Timed out at k=7 after 240 s |

The race-3 witness identifies the worker write at line 1060 and the main
read at line 1082. The other race variant that stopped at k=3 retains
the independent lifetime check described in the 18 December guarded
handle survey.

The publication question in #2357 includes indeterminate pointer bytes
copied through shared memory. Those still require the general pointer
audit. This change only handles proven numeric arguments.

Follow-up issues: #2357.

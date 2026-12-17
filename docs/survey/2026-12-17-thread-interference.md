# Interference in finite SC programs (#1557)

The audit starts from the shared byte implementation in #1975. A used
`pthread_create` selects the threaded walk for the module. The only sequential
fallback discards a failed ledger and stops each path before spawn. It can
report a prefix violation but cannot certify the threaded program.

## Which facts survive another write?

* IR preparation in `ir/load.cpp` marks non-alloca loads and stores volatile
  before combining passes. Forwarding an earlier value or deleting an
  overwritten store would remove an observation from the SC ledger.
* `Walk::privateAddress` requires the exact object of an automatic allocation
  owned by the current thread. A symbolic alias without this evidence takes
  the shared path. The ledger checks the final object domain and rejects
  escapes outside the admitted storage. Globals and heap objects remain
  shared even when the current thread allocated or initialized them.
* A known byte, a pointer tag and a select through a chain of stores all
  describe one memory state. The threaded walker keeps source byte offsets
  and bypasses word and field projections. Shared stores emit events,
  including self-copies. They never update the ordinary store chain.
  Shared loads get fresh event bytes. Ordinary folding still applies to
  private memory, to the initial source and to reconstructing one observed
  value. Invalidating a byte cache at spawn would miss later writes.
* The SC constraints select the latest enabled preceding aliasing write
  per byte, including provenance, or the initial source if none exists.
  Partial overlaps and symbolic locations retain byte selection. Exact
  cells can share a source because all bytes have the same writers and
  clock. Atomic read-modify-write operations also observe the predecessor.
  Unsupported bulk memory operations are refused. Synchronization objects
  use separate state, with direct deadline reads limited to private or
  immutable storage.
* A trip count, a folded read-only recurrence or a final array lambda
  cannot replace intermediate observations. `summarise`, `iterateRest`,
  endless-loop elimination and incremental checkpoint reuse are disabled
  in threaded walks. Bounds can extend explicit execution while retaining
  guards and events. A reachable cut remains a coverage obligation.
  The existing `noTraceReads` reduction retains the possible exit and
  blocked prefix. Repeated failed polls preserve registers and memory,
  failed compare-exchanges do not write, and the supported lock wait
  retains a release/reacquire interval for the environment.
* Sequential induction reads header memory directly and has no transition
  for an environment write. The walker already rejected threaded induction
  at entry. The driver now skips call expansion, candidate generation and
  import, base candidate checks, step workers and step retries for both
  induction flags. This also keeps sequential candidates out of a fallback
  prefix. Complete SC exploration can still prove safety.

## Regression evidence

The interference tests exercise a symbolic byte overwrite of an earlier
whole-word store, a write between successive loop reads (the native replay
forces observations 2, 7, 7), and a joined array scan whose first bound
leaves an open check. They require SUCCESSFUL, FAILED and UNKNOWN respectively.

Follow-up issues: none

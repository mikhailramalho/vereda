# Initialization across paths in ranking memory signs (#1858)

The local cell audit previously searched for an individual store that
dominated each load and an individual store dominating the target header.
Separate branch stores can cover all incoming paths without either store
dominating the join.

For each audited local, record the first full-width store per block.
Start at function entry and traverse successors only from blocks without
a store. The visited blocks are exactly those reachable by a CFG path
with no prior store at block entry. Visiting a block once suffices because
each such path carries the same information. A load in a visited block
must follow its first store. A visited loop header cannot contribute a
pre-state memory fact, even if a store precedes every load in that block.
The existing allocation, lifetime and writer checks still apply. The
existing sign closure joins all stores, including stores on backedges.

## Measurements

Compared Release builds from 1ae21e21d and this change with LLVM 23,
the termination property and a maximum bound of four. At both widths
the separate positive stores now yield SUCCESSFUL by linear ranking
instead of UNKNOWN. Checked prepared IR for distinct branch stores.
Both controls remain UNKNOWN at both widths. One permits a zero step
and the other leaves one incoming path without initialization.

All 15 LP64 C inputs in the SV-Benchmarks termination-input-range-memory
and termination-memory-state directories retained their answers at the
same bound. Eight returned SUCCESSFUL and seven returned UNKNOWN.
The ranking and termination CTest selection passed 1,012 configurations
and skipped 80 with no failures.

Follow-up issues: none

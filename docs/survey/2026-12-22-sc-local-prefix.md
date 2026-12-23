# Shared access admission and local snapshots

The threaded walker used to visit every allocation for every admitted
access. Index object identities by storage class. If the requested identity
or any identity in that class is symbolic, retain the complete scan in
original order. Matching an identity only selects candidates. The existing
guards, lifetime, bounds and release tests still decide validity. Stack
allocation indices survive vector growth and retain every guarded end.

In the SC symbolic history encoding the local read prefix advances in
ledger order. One cursor per thread avoids rescanning the same snapshots.
It stops before writes at the current clock, including every byte of an
RMW. Foreign writes still require their own ordering decisions.

## Local measurements

Release build at 98d570955 and the patch, LLVM 23.1.6, three paired runs
on a shared host. With one joined worker writing 1,200 different volatile
integer globals, median walk time fell from 189 to 65 ms. A 40-call
worker publishing a helper local took 280 and 262 ms. A worker alternating
1,000 symbolic array writes and reads took 673 and 555 ms, with substantial
timing variation. These are formula preparation probes using unreach-call,
unwind 2 and dump-only mode. They do not establish verdict gains.

A direct ledger with 3,500 successive RMW clocks, eight symbolic byte
addresses per clock, took 346 and 176 ms median to encode. The regression
uses the same pattern with four bytes and eight clocks and checks both
satisfiability and exclusion of incorrect prior values.

SMT dumps matched byte for byte on the three worker probes and five
controls covering heap publication, allocation, symbolic reads and shared
stack storage. The changes leave the foreign snapshot and free lookup
paths to the independent work in #2460 and #2467.

Follow-up issues: none.

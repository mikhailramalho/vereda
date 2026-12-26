# Input-dependent stopping visits

A scalar summary can describe several failing iterations. A replay
must identify a reachable target on its chosen input. Absolute visit
numbers and fixed distances between checks both miss the case where
one check fires at an input-dependent index and another at a fixed
index.

Use equality facts from the current visit to propose a stopping index.
This leaves the earlier visit independent for the universal check.
Run the proposed visit with the original state and guards. Exclude a
later visit only when the proposed one would actually block it on the
same input. Retain model proposals for unresolved pairs and reject
compact replay if any possible interference remains.

The review example used to report a violation without a witness.
With checks at 200 and n and inputs from 8 through 1000, both ILP32
and LP64 witnesses select 8 and reach the second target. Swapping
the checks selects the first target instead. Guarding the input check
by odd parity selects 9. An input-dependent offset also works. All
eight witnesses reached their indicated target first under native
UBSan replay.

Follow-up issues: none.

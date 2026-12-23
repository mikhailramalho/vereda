# Reuse entry facts and screen threaded proofs before cloning

The ranking client holds a RankingAnalysis only for the lifetime of the
current function and its CFG analyses. Keep the entry sign solution there.
An alloca's initialization depends on the target header, so record the
headers reached along unwritten paths, and check that set and dominance
when applying constraints. Only the whole-function prefix audit and its
pure helper list are cached. Each target still has its own local memory
and loop checks, and its own solver.

The threaded induction driver runs the structural checks on the original
module before creating a proof copy. A refusal needs neither a clone nor
a points-to graph. Accepted shapes repeat the structural walk to collect
instructions in the copy. No facts about cloned instructions escape to
the original module.

Release builds against 76baac707 used Clang 23.1.6 with -fno-finite-loops
-O0 -Xclang -disable-O0-optnone -g -emit-llvm -c. A noinline function
called twice runs 175 sequential loops. While x is positive each loop
sets a global initially equal to one to a positive nondeterministic
integer or its previous value, then subtracts the global from x. Before
the next loop, x gets a fresh nondeterministic value. Under --property
termination --max-k-step 4 the median total time across three pairs fell
from 956 to 854 ms. Both builds proved termination by linear ranking.

A pthread_join with a nonnull result slot rejects sequentialization.
With 5,000 unused functions the median total time stayed flat at 77 and
78 ms under --property no-overflow --k-induction --max-k-step 4.
Both fell back to threaded verification.

Follow-up issues: none.

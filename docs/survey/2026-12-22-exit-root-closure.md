# Prove heap reachability at individual exits

An allocation failure can exit with a growing heap chain still reachable from
a local. Building the symbolic leak graph for every such exit made the solver
rediscover reachability at every bound. On uthash SFH test7-1 the k3 dump
already has four reach variables. A 24 s CPU profile on main spent 61% of
samples in CaDiCaL propagation.

Use the existing exit snapshot and its guard to prove a sufficient condition.
Seed a worklist only from definite roots. Cross a definite edge only when its
source is definitely live. A cycle cannot seed itself. If each reportable heap
object is reached or definitely dead, this exit contributes no leak. Otherwise
keep the original graph for the entire exit, including all uncertain predicates.
An exit does not change the roots or edges of later snapshots.

## Measurements

At cb8c0dc98 each 32-bit valid-memsafety task ran through the wrapper on two
CPUs with 6 GiB address space and 60 s. Neither version finished a full-size
task. All five expect TRUE, with zero wrong answers. The table shows the last
bound attempted. For SFH test7-1 the forgotten-memory claim count fell from
308 to zero. Unwinding checks still use the solver. Peak RSS on that task
rose from 590 to 780 MiB as the trial reached a deeper bound.

For a completed control I reduced both 1,000-iteration loops to 100 iterations
in each input. All five returned TRUE both ways. The last columns give wall
seconds for these reduced inputs.

| Hash and case | Main k | Trial k | Main s | Trial s |
|---|---:|---:|---:|---:|
| SFH 7-1 | 201 | 211 | 9.01 | 2.40 |
| SFH 7-2 | 199 | 213 | 9.21 | 2.40 |
| JEN 7-1 | 161 | 171 | 8.91 | 2.50 |
| FNV 7-1 | 203 | 299 | 9.11 | 2.40 |
| BER 7-1 | 201 | 299 | 9.11 | 2.40 |

## Joint measurement

Adding the fixed-offset address tracking change from 8cf530b97 to this build
also removed an independent address-layout cost. All five full-size tasks
then returned TRUE at k1001. In the same table order the wall times were
5.51, 5.50, 5.61, 6.61 and 6.41 s. The standalone change here touches only
the leak graph.

All 376 existing memtrack, leak and memsafety controls passed. The new
32-bit and 64-bit SMT checks show the rooted chain no longer needs reach
variables. The earlier unlink and lost-cycle tests still report leaks.

Follow-up issues: none

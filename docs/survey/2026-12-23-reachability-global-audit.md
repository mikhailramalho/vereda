# Reuse global audits during reachability exclusion

The FALSE gap list from nightly 51246839611 includes 24 Problem07 tasks.
In a 45 s cycles profile of Problem07_label20, excludes accounted for
60.82% of samples and Instruction::getFunction another 12.50%. Every
branch testing a global repeated an audit of the global's uses. Negative
results were especially expensive for globals with many loads and stores.

Cache both outcomes by global within each exclusion pass. This leaves
path-dependent load values and selection of the first mutable candidate
alone. The second pass has a fresh cache.

Compared with d38c9237c, a plain incremental run limited to the first
bound on Problem07_label20 went from exceeding 100 s to returning
UNKNOWN in 7.61 s. For the ten evenly spaced eca-rers2012 tasks from
the supplied list, I ran the unreach-call wrapper with two CPUs and a
60 s wall limit in each mode.

| Mode | Main correct FALSE | Patched correct FALSE | Wrong on either |
|---|---:|---:|---:|
| Plain incremental BMC | 5 | 5 | 0 |
| Incremental with k-induction | 0 | 0 | 0 |

Every other run timed out. Plain BMC reached the solve at k=5 for
Problem07_label20 and Problem07_label58, both previously stuck before
k=1. The completed walks totaled 36.74 and 37.14 seconds respectively,
with peak RSS 1056 and 1041 MiB. With induction, generating witness
declarations still consumed the budget before the binary could run.
The other eight induction runs timed out solving the step. No scheduling
changes were made. All 161 focused reachability, global and witness
regressions passed.

Follow-up issues: none

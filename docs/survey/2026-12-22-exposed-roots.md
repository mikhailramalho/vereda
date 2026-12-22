# Reuse allocation order and leak predicates

Memory already appends exposed object ids in allocation order and removes
rolled-back ids. Skip its null sentinel for scans that previously walked
all objects and tested the exposed flag. Keep the distinct code exclusion
when collecting roots. The complete base table still pins every laid-out
object, including private objects.

A leak query now borrows each incoming adjacency map. It builds a guarded
live predicate once per predecessor in first-use order. Sources without
incoming edges still get their root constraints. Both query modes retain
the original reachability and rank rules.

Six alternating pairs against 98d570955 with LLVM 23.1.6 gave these local
medians for direct Memory operations, excluding construction of the input
and solver time.

| Probe | Main | Changed |
|---|---:|---:|
| 20,000 appendExposedObjects calls over 10,000 stack objects, every 2,000th exposed | 612 ms | 10.6 ms |
| 10 ExistsLeak queries over a complete directed graph of 128 nodes without self edges | 213 ms | 183 ms |

The first probe clears the output vector between scans and checks for five
roots. The second has true edges, two symbolic Boolean factors per live
predicate, no roots and all nodes reportable. These probes isolate the
operations and do not estimate end-to-end verifier speedups.

Follow-up issues: none

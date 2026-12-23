# Reuse candidate arrivals and historical pointer lookups

Each header visit builds the PHI positions once and looks for previously
evaluated values before resolving an arrival. Loads are shared only within
the same incoming state. Historical object partitions use the site index,
keeping the conservative fallback for unknown sites. Changes to the
history and rollback invalidate the answer cache.

On 4162b1b3a versus this branch, five paired runs of a 20-cell affine
array invariant at -m64 and k=1 took median 4.894 versus 4.864 seconds.
The loop starts with a[i] = i+1 and adds i+1 on each iteration, then checks
the last cell against the first times the length. With --dump-smt-only,
20 and 60 cells took 177 versus 178 ms and 264 versus 262 ms. The
kinduction_heap_history_read.c test took 175 versus 174 ms. These
measurements show no material wall-time change.

The history, candidate, affine, invariant and k-induction selection
passed 1,933 tests with 13 skipped, including six reruns after building
the direct test binaries.

Follow-up issues: none

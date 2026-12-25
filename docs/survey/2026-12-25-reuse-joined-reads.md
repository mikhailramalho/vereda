# Reuse a cached read after a memory join

The first implementation in #2739 always selected from the common array
after peeling disjoint stores. Even the first read at an index could then
change array terms used later in the walk. On 32_floppy this changed the
number of checks from 397 to 396 and the walk reached 875 MB rather than
about 645 MB. The original PR head reached the local 180 CPU second limit.

Keep the existing scalar folds first. If both arms reached the same array
and a scalar fold failed, reuse a previous constant-index read from that
array if one exists. A cache miss leaves the original solver array alone.
This uses the same disjointness proof on every join. A symbolic write
that might alias still stops the search.

For esbmc/32_floppy run 2 the new k=1 SMT dump matches f355d3d0b byte for
byte. Both builds report FAILED. In a concurrent pair on a busy host the
base and change respectively took 21.91 and 22.46 seconds to walk, 53.95
and 54.16 seconds to solve, and 72.78 and 73.93 seconds of user CPU
including the frontend. Both emitted 397 checks.

The ILP32 k-induction run of hardness_wrappers_wrapper_sp_file-123 still
proves TRUE at k=1 in 0.76 to 0.84 seconds of user CPU over three runs.
The store-read test checks term identity on a cache hit and leaves two
distinct, solver-checked equivalent reads on a miss. All 32 focused tests
passed.

Follow-up issues: none

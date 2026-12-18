# Shared initialization arrays in the dp83640 queries

## What reaches the solver

On 5a7b0c6cb the cilled input still has paired runs of 964 stores in
the bound-one SMT dump. The data run starts from memory#0. The provenance
run starts from an array filled with the environment tag (-3). A plain
initialized byte carries the integer tag (-1). Consequently those tag
stores change the array, even when their byte address has never been
written before. A trial that looked through up to 128 stores and joins
for an identical old constant left both dumps' store counts unchanged.
The cpp input has a 721-store provenance run.

The [first-solve profile](2026-12-17-dp83640-first-solve.md) locates the
objects in these histories. The [direct cancellation experiment](2026-12-17-read-store-cancellation.md)
shows why stopping at the first possible alias leaves most of them intact.
I tried moving the work into the initialization step.

* **Ranges** replaced the provenance stores for a fully known shared
  object of at least 16 bytes with one range test, after verifying that
  every offset was present and carried the integer tag. A read with a
  different object ID or an offset outside the extent reads the previous
  array. An undecided address retains both outcomes. Byte stores remain.
* **Base bytes** kept a snapshot of initialized bytes when global
  initialization left the fresh shared data array intact. At flush time,
  while the backing array still matched that snapshot and the byte still
  had its initial value, an equality constrained the corresponding base
  array select. Other writes used ordinary stores. This trial assumes
  that no earlier observation needs an unconstrained value at those
  initialized addresses. It also changed the cilled check count from
  32 to 33, so it would require a separate correctness review.
* **Combined** added a single range function to the base-byte trial
  for batches of at least 256 plain tags in fewer than 64 contiguous
  runs. Each run tests both object and offset. The previous array
  supplies misses and explicit stores retain the exceptional tags.

## Measurements

The timing runs used LLVM 23.1.6, Bitwuzla, LP64, incremental BMC,
k-induction, unreach-call, an 8 GiB address-space limit and a 60 second
wall limit including compilation. Inputs ran in pairs, sometimes alongside
diagnostic jobs. Each time is a single observation. Both drivers timed
out in the first solve for every timed configuration. The lower bounds
use the first solver progress message and the deadline. RSS is GNU time
maximum resident set size in MiB. Lower RSS at timeout can simply reflect
less time spent solving.

| Trial | Cilled first solve s / RSS | Cpp first solve s / RSS | Alias safe s / RSS | Dead float s / RSS | Pointer alias s / RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| Main | >58.1 / 1967 | >29.3 / 1601 | 0.001 / 45 | 0.013 / 44 | 0.001 / 47 |
| Ranges | >57.7 / 2531 | >24.8 / 1436 | 0.002 / 45 | 0.014 / 45 | 0.001 / 47 |
| Base bytes | >58.2 / 1941 | >29.0 / 1468 | 0.001 / 45 | 0.013 / 45 | 0.001 / 47 |
| Combined | >58.3 / 2620 | >31.5 / 1529 | 0.002 / 45 | 0.014 / 45 | 0.001 / 47 |

All four versions returned SUCCESSFUL for object_partition_alias_safe
and FAILED for object_partition_dead_float_false and pointer_word_alias_fail.
The 26 focused CTest cases for store reads, object partitions, pointer
words and interleaved stores passed on both base-byte variants.

The separate diagnostic runs used --dump-smt-only --max-k-step 1 with
incremental BMC and no induction. Counts cover the complete emitted
formula. The solver can see a different set of assertions in a timed run.

| Trial | Cilled stores / selects | Cpp stores / selects |
| --- | ---: | ---: |
| Main | 3319 / 570 | 4692 / 5204 |
| Ranges | 3626 / 4409 | 4857 / 8564 |
| Base bytes | 2355 / 1554 | 3715 / 6165 |
| Combined | 2919 / 4639 | 4243 / 8894 |

Removing 964 and 977 byte stores respectively left the corresponding
provenance chains intact. Grouping provenance writes increased the
number of selects in both formulas. None of these experiments resolved
the timeout. Keep the existing encoding.

Follow-up issue: #2068

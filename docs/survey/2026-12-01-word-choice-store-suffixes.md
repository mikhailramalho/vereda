# Read words through short store suffixes in array choices (#668)

Recorded 2026-12-01, against main at 9972dd0e.

## Decision

The immediate read-over-write fold from #669 only sees the newest byte of a
word store. Each arm of a byte-backed 32-bit write has four stores, so the
other three byte reads remain array selects. Terms now searches up to eight
stores in each arm of an array choice. Both arms must resolve before it
builds the selected value; otherwise the existing exact read stays in place.
The immediate-store fast path remains first.

An index is compared as an optional identical concatenated prefix, a common
bitvector base, and a modular constant displacement. Inspection strips at
most eight additions or constant-right subtractions per index. A prefix may
be symbolic, but it must be identical: different symbolic prefixes can alias.
Equal displacements select the newest write; unequal displacements under the
same base, prefix and width cannot alias, including at modular wraparound.
Any unresolved index stops the search. No path facts, solver queries, or
new terms are used to establish a skipped store's disjointness. Keeping the
inspection structural avoids constructing discarded SMT terms on misses.

## Coverage

The store-read unit test asks the solver to prove equivalence to independent
raw array selects. It covers two-, four- and eight-byte writes, 8/32/64-bit
indices, plain indices and constant or symbolic object prefixes, both addition
orders, wrapped negative offsets, repeated writes, potentially aliasing newer
stores, and the ninth-store fallback. Distinct symbolic prefixes are tested
with an equality model so they cannot accidentally be treated as disjoint.

The C regression has 16/32/64-bit words on both data models, including a small
object that uses shared byte arrays. It folds the remaining safe check to
false, while the parent retains one check and fails the new dump expectation.
Inverted assertions still fail. A 64-call fixture exercises accumulated array
reads with loop summaries disabled, so the performance suite can compare
both binaries using exactly the same new fixture.

## Measurements

Three-run medians for that fixture, LLVM 23.1.6 and camada 0.26:

| Target | CPU seconds, parent → change | Wall seconds | Peak MiB |
|---|---:|---:|---:|
| 64-bit | 2.82 → 0.13 | 2.845 → 0.152 | 106.6 → 41.1 |
| 32-bit | 2.06 → 0.13 | 2.074 → 0.151 | 89.6 → 43.4 |

The 64-bit SMT dump falls from 308,621 to 67,849 bytes, with array selects
192 → 0 and stores 512 → 0. The repeated fixture still retains one check,
but its formula no longer needs arrays.

The eight-test benchmark reports no regressions: it includes both versions
of the new loop fixture, store-chain and two-object reads, github_302,
lib_expf_false, lib_sinf_false and 32_floppy. The latter is 86.24 → 87.17 s
wall time, within measurement variation. All verdicts agree.

Three SV-Benchmarks array tasks retain their verdicts and approximately the
same peak memory in three paired runs. copysome1-1 CPU is 15.60 → 15.15 s,
and copysome1-2 is 20.03 → 18.49 s. array_ptr_single_elem_init-2 is slower
in that run (16.48 → 17.78 s); a sequential alternating three-run recheck
on one core narrows this to 13.72 → 14.17 s CPU (+3.3%), with unchanged
memory. This small remaining cost is accepted for the word-read improvement;
the broader samples do not establish an overall ReachSafety speedup.

The Vereda suite passes all 1,341 registered tests with its existing
path_facts_late_branch KNOWNBUG skipped. The sparse imported sample passes:
79 executed and 85 skipped, no failures. The 15 targeted store-read and C
configurations also pass. This is not a full ReachSafety sweep.

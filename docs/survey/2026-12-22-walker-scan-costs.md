# Reuse header and read information within a walk

Index candidate positions by header in their original order, separately
for ordinary and inner candidates. A retained walk clears both indexes on
advance because other steps can edit the lists. PHIs at a block share
arrival guards. Memory checks keep the guarded emission test for property
numbering and simplify the raw predicate given the guard. Witness replay
stops searching for later calls when the entire summary is already needed.

A forward scan of memchr and memcmp stops at a definite answer. Earlier
symbolic decisions still take priority, and a symbolic length can exclude
the deciding byte and every later byte. Nine signed bits cover every
unsigned byte difference before sign extension to 32 bits.

In SC, a read shares alias terms across its scans of possible writes.
A foreign snapshot ordered before the read is visible. To exclude one
ordered after the read, require that the read guard imply the writer
guard too, since each snapshot carries earlier stores.

Release LLVM 23.1.6 at d6bb3f0c3, median of three runs, --unwind 2.
A 16 KiB probe with a symbolic first byte and a definite second-byte
difference dropped from 117 ms to 12 ms. lib_memcmp remained at 19 ms
and lib_memchr at 12 ms. The probe is now memcmp_decided_prefix and
passes at both widths. The other optimizations have no isolated timing.

Of 1440 focused tests, 1438 passed and one skipped. guarded_witness
received GCC as the configured C compiler and passed when rerun with
Clang 23. Rebuilt sc_clock_ranks and memory_reuse_candidates passed too.

Follow-up issues: none

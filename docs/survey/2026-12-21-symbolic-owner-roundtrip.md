# Reusing symbolic pointers after integer arithmetic

A pointer with several possible owners can encode its base as a read
from the layout table. Decoding the base plus a displacement by testing
every exposed object loses the original selector. Even a comparison
against the original pointer then needs the solver to reconstruct the
layout.

Recover the selector when the read is from the current base table and
all possible rows are known, pinned, exposed, live and unreused. Prove
the actual pointer-width displacement strictly below every size. This
includes wrapped integer displacements that are in bounds after the
addition. There is no search through truncations or extensions. Leave
one-past addresses to the existing decoder since an observed object
may begin there. Also retain full decoding for possible frees, historical
objects, deferred addresses and custom existence checks.

A separate opportunity arises when a pointer load chooses between an
integer decode and typed provenance. The typed offset is the loaded
bits minus the base, or zero when the bases already match. If the
integer decode also has an exact inverse for those bits, the whole
choice re-encodes to the same bits. Cache that inverse only for the
unchanged choice. Address observation still publishes the base rows,
and subsequent integer arithmetic must independently pass the owner
proof or use the general decoder.

## Matched runs

Release builds from 9a889fcb0 and this change with LLVM 23.1.6 and
Bitwuzla 0.11.1 on the same shared host. All eight synthetic runs and
eight existing controls returned SUCCESSFUL. Times are wall seconds
for two runs per binary, alternating the order across pairs.

| Control | Base | Change |
| --- | --- | --- |
| Eight owners, -m32 | 43.85, 47.27 | 0.20, 0.20 |
| Eight owners, -m64 | 1.90, 1.90 | 0.20, 0.20 |
| mem_roundtrip_table_safe, -m64 | 7.11, 6.71 | 7.31, 6.91 |
| mem_store_two_objects, test flags | 7.71, 7.71 | 7.81, 7.71 |

The synthetic control selects one of eight global 2048-byte arrays by
a nondeterministic unsigned index, defaulting to the last. For each
constant k from 1 through 4 it asserts that a noinline helper returning
(unsigned char *)((uintptr_t)p + k) equals p + k, with --unwind 1.
The two existing controls show no comparable gain. The new tests cover
both widths, mixed integer bytes, wrapping, one-past access, narrowing
and allocation reuse. All 208 focused pointer, layout, provenance,
reuse and witness CTests passed.

## vmwgfx

Run vereda-wrapper.py with explicit binaries, --incremental-bmc
--k-induction -m64 and unreach-call.prp on ldv-linux-3.4-simple main3
and ldv-consumption main2. Allow 300 seconds wall to reach the solver
and limit virtual address space to 5,859,375 KiB per process. This
local cap differs from a resident-memory limit.

| Task | Base wall s / peak KiB | Change wall s / peak KiB | Both |
| --- | --- | --- | --- |
| main3 | 136.96 / 5,141,780 | 140.87 / 5,268,460 | OOM in first solver call |
| main2 | 239.68 / 5,378,604 | 243.38 / 5,354,040 | OOM during walk, no property query |

Main3 walked 79 checks in 65.06 vs 65.20 seconds. A separate diagnostic
build printed the first formula at the actual Bitwuzla check-sat call
without assumptions. Counts are textual SMT-LIB occurrences.

| First query | Base | Change |
| --- | ---: | ---: |
| Bytes | 144,380,219 | 135,486,668 |
| bvule | 539,127 | 479,158 |
| ite | 1,304,297 | 1,207,964 |
| Assertions | 452,250 | 452,421 |

With only the symbolic owner proof, the query was byte-identical to
base. With only the mixed-load inverse, it was byte-identical to the
combined change. The smaller query does not improve the end-to-end
result on either task.

Follow-up issues: none

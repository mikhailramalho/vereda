# Private objects' bases in the symbolic base table (#848, #689)

Private pointers stored through conditional destinations can load with symbolic
object IDs. Main left private `bases[id]` rows free, allowing the right ID with
the wrong offset. PR #1021 pins every materialized object's row; its API tests
cover this invariant at 32 and 64 bits, with satisfiable controls. No C-level
wrong verdict has been demonstrated.

## Targeted pinning

`base()` now asks `candidates(obj, true, &unknown)` for a path-independent,
complete set. It keeps the array select and publishes only that set’s rows,
once, preserving main's exposed-object layout policy. A complete ID set cannot
name an omitted row or an allocation made later: that is why those constraints
may be omitted. Later decodes can publish more rows. Materializing unrelated private addresses adds
no rows. Rollback clears per-object publication bookkeeping.

An unexplained term/array, invalid ID, or provenance traversal budget exhaustion
retains the full-table fallback, including future materialized private objects.
Using candidates()'s ordinary exposed-only fallback here would be unsound.
The arbitrary-symbolic-ID API tests still require this general invariant.

The expanded API tests cover small choices with only their candidate rows, larger
provenance arrays, later candidate insertion, and broadening an existing table
to an opaque ID, at both widths. No new C examples were introduced.

## Local measurements

The bound-8 27_exStbFb formula has 12 distinct symbolic base selects on main,
the original PR, and this change. Row equalities are 40, 54, and 43 respectively.
The PR's extra global row equalities increase solver work without a material
walk change; this change removes 11 rows outside all observed complete candidate sets.
It retains the required private candidates.

<!-- local-results -->
Local medians, two runs per binary. Solve ratios use each comparison’s
paired main median; the final column is wall s / summed solve s / peak MiB:

| Task | PR/main solve | Targeted/main solve | Targeted wall / solve / MiB |
|---|---:|---:|---:|
| 27_exStbFb.c | 1.59x | 0.88x | 74.21 / 70.83 / 847 |
| 27_exStbFb.c.ll | 1.65x | 0.84x | 70.27 / 66.85 / 835 |
| 32_floppy.c | 1.03x | 1.07x | 132.43 / 125.31 / 1730 |
| 32_floppy.c.ll | 0.96x | 0.97x | 132.67 / 126.24 / 1723 |
| 33_s3_srvr_blast_04.c | 1.00x | 1.01x | 208.59 / 206.89 / 1272 |

Every verdict is FAILED. Comparisons were interleaved main/change/change/main
after the reported external load ended. Earlier loaded-machine timings and
model-less copied-binary re-takes are excluded. Projection variants were also
re-timed; their excessive walk cost remained. API checks pass at both widths.
Suite: 2,456/2,456 passed (497.16 s).
Perf-box validation remains pending; exact pairs,
flags, hashes and raw results are in `scratch/REPORT.md`.
<!-- /local-results -->

## Rejected: batching #689's conditional stores

#689 is the cost of `Memory::writeByte` splitting a store through a
conditional constant destination (`s` or NULL after a failed malloc) and
guarding each side's old bytes, which `Memory::storeBytes` repeats per byte.
A version that batched the data arrays, kept the guarded provenance in the
byte cache and kept each object's storage, passed its API checks but doubled
the time on 33_s3_srvr_blast_04 (166 → 332 s CPU, 1.29 → 1.58 GB, two pairs
in opposite orders on the shared machine, the same verdict). It was removed.
Moving provenance guards into array choices instead can hide lost
allocations, and promoting shared objects can expose stale provenance after
a later cache flush. Under valgrind and ASan, the program's write through
NULL never returns (SIGSEGV), so the existing verdicts, which read the
written value back, stay as they are.

#689 stays open for the cost.

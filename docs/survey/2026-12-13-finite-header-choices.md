# Pointer choices at an arbitrary loop header

The [comparison][ci] on #1798 flagged five tests. Almost all the extra
time went to solving the inductive step. The earlier code could decline
that step entirely.

[ci]: https://github.com/mikhailramalho/vereda/actions/runs/49185031160

Without arithmetic, a cycle of pointer PHIs and selects can only
choose among its inputs. Keep every incoming pointer and choose
independently at each PHI. A shift still needs an arbitrary offset.
An unknown source still needs an arbitrary pointer.

Follow all returns of an ordinary direct call when collecting writes.
If a slot receives whole global addresses or null, keep its entry bytes
or one of the complete stores. A later write through that slot can
reach any of those targets. Check that the union misses all source
slots. On a partial overlap or unresolved alias, forget every object.

An allocation returned through a wrapper may also fail. Cover both
object zero and all historical sites. Forget the entire slot object
in that case. An allocation made before the loop has a concrete
identity, even if the loop calls the same wrapper.

## Comparison

Median wall seconds / peak MiB over three runs in rotating order with
two workers pinned to separate cores, 120 s and 8 GiB per run. Pre is
726f490b7 and main is c53ae6ea6. All five verdicts stayed the same.

| Test (short name) | Pre | Main | Revised |
| --- | --- | --- | --- |
| heap_root_callee_cond_entry_fail | 0.16/48.1 | 2.37/85.5 | 0.21/48.1 |
| direct_slot_written_false@4 | 0.16/44.3 | 2.13/80.1 | 0.72/55.6 |
| symbolic_links_unknown@2 | 0.20/44.9 | 1.78/61.9 | 0.30/50.9 |
| incremental-09 | 0.18/94.7 | 0.58/101.4 | 0.17/89.4 |
| heap_fresh_rerun_fail | 0.22/47.4 | 1.78/83.4 | 0.57/58.1 |

Direct slot still costs 0.56 s more than before #1798. Its step solve
fell from 1.961 s on main to 0.560 s and walk from 6 to 3 ms.
It, symbolic links and fresh rerun still use over 10% more memory
than before #1798.

Twelve more configurations ran once per build. All three new proofs
from #1798 held. The PHI swap went from UNKNOWN to proved at k=1 at
both widths. Store through top took 16.70 s and 114 MiB on main,
17.24 s and 122 MiB here. One pair cannot establish a trend.

## Checks

The Vereda suite, imported pointer writes and incremental-09 had
6,205 passes, 14 skips and no failures. All 216 independent review
runs matched main, including five timeouts. The new tests also ran
with ASan and UBSan using Clang at 64 bits and GCC at 32 bits.

Keeping only the last origin of a shifted PHI reproduces the old
guard mutation. It made kinduction_phi_origin_false report SUCCESSFUL
instead of FAILED at both widths. The regression caught both.

Follow-up issues: #1782.

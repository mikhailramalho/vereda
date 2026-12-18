# Exposed objects at bound one

Measured a 60-task sample (36 concurrency tasks that ran out of memory or timed out in run 50363373330, 24 sequential tasks that ran out of memory in run 50214903196) with each YAML data model and property,
unwind 1, six workers, a 120-second cap and an 8 GiB address-space limit.
Statistics are emitted during global initialization and allocation, before solving;
the final total includes allocations made while walking. A killed walk can therefore
have a partial allocation inventory. Sizes of symbolic allocations are printed as
`symbolic` and omitted from the byte sum. Objects are allocation instances, not
unique source declarations across frames or threads.

A temporary `--exposure-stats` diagnostic (not merged) printed tab-separated name, kind, bytes, initial byte writes,
zero-valued initial byte writes, and capture cause. Capture causes identify the
first stopping use encountered by LLVM capture tracking, not source execution order.
External declarations and errno have explicit policy reasons. Heap allocations
are exposed by allocation policy, without requiring a capture use.

## Ranked measurements

The following grouping uses the printed capture reason. Categories are mutually
exclusive; tasks affected can overlap. This is a conservative inventory of reasons,
not a proof that any captured instruction executes.

| Cause (ranked by bytes) | Tasks | Bytes | Initial byte writes | Zero writes | Sound to exclude as a group? |
|---|---:|---:|---:|---:|---|
| Heap allocation policy | 21 | 990396 | 0 | 0 | No: allocated pointers can escape and be recovered. |
| Call/return capture | 46 | 862413 | 2128 | 2128 | No: passing or returning pointers can publish them. |
| Pointer publication in stores | 13 | 148693 | 57658 | 57658 | No: stored pointers can be read later. |
| External declarations | 8 | 73551 | 0 | 0 | No: the external environment knows their addresses. |
| Other capture uses | 12 | 38822 | 23773 | 23773 | No exclusion established. |
| Thread/volatile observations | 36 | 26961 | 1213 | 1213 | No: thread communication must retain the observed objects. |
| Function captures | 48 | 393 | 0 | 0 | No: indirect calls need their targets. |
| Global initializers | 3 | 23 | 0 | 0 | No: initialized pointer slots can publish addresses. |

By initial writes the order is pointer publication (57658), other uses (23773),
call/return capture (2128), and thread/volatile observations (1213); all other
groups contribute zero. All 84772 counted writes are zero-valued.
Nine LDV tasks each allocate an 81920-byte block in `TDXFV_malloc`.
An external `__per_cpu_offset` accounts for 65536 bytes in another task.
Neither observation proves that the corresponding object can safely be excluded.
No retention-list cause was observed in this prepared-IR sample.

## Interpretation and limits

These counters measure writes performed by initialization, including cached byte
writes. They do **not** count surviving SMT `store` nodes: byte caches, bulk fills,
separate arrays and term folding can change that number. In particular, an object
initialized using a constant array can have bytes but zero counted writes. Exact
query-store attribution remains unverified; the write ranking must not be reported
as a solver-store reduction. Heap and stack initial-write counts are zero because
these objects do not participate in global initial-memory construction.

Kinds for globals use the existing debug-information convention: source debug
information means program global; unnamed constant storage means string literal;
remaining globals mean model global. Declarations lacking debug information can
therefore appear as model globals even when declared by the program. Classification
by the explicit external-declaration reason avoids inferring model ownership from
that heuristic. No call-graph reachability proof or model read-footprint analysis
was performed. Consequently the sample does not establish dead-code-only captures,
unused model objects or first-byte-only literal reads as removable causes.

Four no-overflow tasks originally returned before walking. Their rows above
come from a temporary diagnostic build that bypassed that shortcut. That bypass
was removed because it changed verdicts; the diagnostic did not provide
an inventory for those early-return paths. Their diagnostic verdicts are not
comparable to ordinary verification verdicts.

No exposure rule was changed: the leading cause cannot soundly be excluded as a
group. There is no before/after optimization comparison or claimed memory saving.
At bound one the concurrency tasks stay near 50 MB with a few hundred
exposed bytes, so their memory goes to the SC encoding at later bounds, not
to exposed objects. The sequential tasks' initial writes are all zero bytes,
which a constant-zero initial memory could avoid; that is not measured here.

Follow-up issues: none

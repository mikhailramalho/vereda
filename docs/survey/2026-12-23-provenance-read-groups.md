# Group source reads during pointer discovery

On the 64-bit sgi-gru task, the 13th copy has a symbolic length. The next
expensive opaque call (number 78) spends its early time building the shared
pointer summary. Sampling an instrumented main build from that point found
collectCandidates under addProvToBag. It had yet to reach emitBag.

Each byte can choose among many array reads. A per-array cache still walks
the overlapping histories of all the cold sources separately. Since the
candidate query ignores the read index, the union of the reachable IDs is
the union from a traversal seeded with all these arrays. The fallback for
unexplained memory is the disjunction of their fallback flags. A visited set
shared across the traversal also handles cycles in provenance explanations.

Keep the most recent group within one Memory::pointers call, where the state and
integer policy stay fixed. Match the complete ordered sequence of uncached
array terms. Reordering can only miss the cache. Individual arrays keep
their independent summaries. Expand a cached selector or header tag only
once in each traversal, since even one selector can append thousands of
IDs every time a store mentions it. Read guards, index filtering, exposure and
the per-object edge conditions are unchanged. A prototype that cached
individual nested reads bottom-up still revisited shared scalar choices.

## Measurement

I used a Release build of d17259f44 and the change with LLVM 23.1.6. The
command below uses the SV-Benchmarks C tree in SV. Each driver run had
an 8 GiB address-space limit. Timers and counters were external to the
production change.

```sh
python3 vereda-wrapper.py -p "$SV"/properties/unreach-call.prp --arch 64 \
  "$SV"/ldv-linux-4.2-rc1/*sgi-gru*.i --k-induction --incremental-bmc \
  --k-step 2 --max-k-step 3 --bin "$BIN" --clang "$CLANG"
```

I counted scalar candidate misses and worklist pops starting at opaque call
76. The first 77 calls matched in graph row and edge counts. Both builds
entered shared discovery at call 78 with 7,139,884 retained terms. The
table uses elapsed time since that entry. Query numbers count scalar
misses, including the earlier ones. Array and scalar counts are cumulative
worklist pops in millions.

| Query | Main wall | Change wall | Main arrays / scalars | Change arrays / scalars |
| --- | ---: | ---: | ---: | ---: |
| 500 | 158.00 s | 2.26 s | 310.19 / 286.51 | 2.23 / 1.94 |
| 800 | 185.61 s | 44.66 s | 310.47 / 286.62 | 4.42 / 2.72 |
| 900 | 197.72 s | 60.79 s | 310.47 / 286.62 | 4.42 / 2.72 |

From process start, query 900 took 320.93 s on main and 181.53 s here.
At that point the process high-water mark was 1.48 GiB here. Main peaked
at 2.33 GiB over its entire 330 s measurement. A separate main run sampled
at query 500 used 1.94 GiB, versus 1.38 GiB here. Grouping alone reached
3.18 GiB at query 800 before the repeated selector expansion was removed.

Both builds finished k = 1 and were still walking the k = 3 base case in
shared discovery when measured. Neither emitted the shared bags for call
78 or produced a verdict. The changed build reached query 1100 by 213 s
inside a 218 s measurement. After query 500, resolving concrete keys against
current memory takes much of the remaining time. Skipping the data part of
those reads alone did little for the initial group of misses.

The native provenance test checks two different reads of the same pair of
sources and a separate read that must exclude the other source's exclusive
target, at both pointer widths.

The targeted CTest selection covered opaque calls, havoc, provenance,
copies, leak checks, rollback and pointer tables. Of 696 selected tests,
694 passed. The two existing KNOWNBUG runs of leak_bytes_uintptr skipped.

Follow-up issues: none.

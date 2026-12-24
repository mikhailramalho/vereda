# Scalar provenance choices with shared array history

A scalar pointer may select a value from several provenance arrays. After
#2581 only the graph builder for opaque calls shared a traversal across
sibling reads. An ordinary scalar cache miss still walked each uncached
array independently. When the roots shared a large history this visited
the same stores and choices many times.

Use the existing multi-root walk whenever more than one uncached array
remains. It visits each shared subgraph once, collecting the union of
possible object IDs and ORing the unknown-memory fallback. The caller
deduplicates and caches that result for the scalar. A joint walk cannot
install the union as any one array's summary. Exact byte groups and
single-source lookups still reuse their own summaries. A later query for
an individual root may need to walk it again.

## Measurement

I used LLVM 23.1.6 Release builds of #2581 (c8409eb6d) with the #2584
copy-provenance changes on both sides to reach the expensive scalar
queries after the 85th opaque call. The only difference between builds
was the scalar traversal. SV denotes the SV-Benchmarks C directory.

```sh
python3 vereda-wrapper.py -p "$SV"/properties/unreach-call.prp --arch 64 \
  "$SV"/ldv-linux-4.2-rc1/*sgi-gru*.i --k-induction --incremental-bmc \
  --k-step 2 --max-k-step 3 --bin "$BIN" --clang "$CLANG"
```

Temporary counters numbered scalar candidate cache misses from opaque
call 76 and counted array worklist pops. I timed the interval from
completion of graph 85 to scalar miss 9,200. Both builds reached graph
85 with 287 rows, 74,550 edges and 8,009,311 retained terms.

| Measurement | Separate walks | Shared walk |
|---|---:|---:|
| Array pops between misses 9,100 and 9,200 | 235,270,775 | 7,995,583 |
| Graph 85 to miss 9,200, wall seconds | 170.94 | 52.84 |
| Retained terms at miss 9,200 | 9,253,247 | 9,253,247 |
| Peak RSS at miss 9,200, KiB | 1,906,720 | 1,853,312 |
| Last graph completed within 550 seconds | 85 | 99 |

Clean runs with an external 750-second deadline and 8 GiB address-space
limit completed k=1 and timed out walking k=3 without a verdict. Peak RSS
at that deadline increased from 2,580,212 to 3,294,144 KiB. The two
instrumented runs also showed higher peak RSS for the shared walk at
their deadline, when they were at different points in the program. The
gain demonstrated here is faster progress through this part of the walk.

On main with #2581 (e0a8bbc55), 756 focused and broader memory tests
passed. Both existing leak_bytes_uintptr KNOWNBUG runs skipped. The new
32- and 64-bit scalar choice test checks that private targets survive the
union and the exposed-object fallback stays local to the unknown array
when querying each arm separately.

Follow-up issues: none.

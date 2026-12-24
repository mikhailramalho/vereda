# Materializing copied provenance in pointer discovery

The 64-bit sgi-gru task still spent several minutes building the graph of
the 78th opaque call with #2581 (c8409eb6d). I used the same Release build
configuration and LLVM 23.1.6 with the following command, where SV is the
SV-Benchmarks C tree.

```sh
python3 vereda-wrapper.py -p "$SV"/properties/unreach-call.prp --arch 64 \
  "$SV"/ldv-linux-4.2-rc1/*sgi-gru*.i --k-induction --incremental-bmc \
  --k-step 2 --max-k-step 3 --bin "$BIN" --clang "$CLANG"
```

## Two costs in the same walk

I started a 2 ms CPU sampler at scalar candidate miss 900, counting misses
from opaque call 76. Of the first 60,000 samples, 59,904 were resolving
concrete keys against the current arrays. The graph needs the provenance
of the last written byte. Reading the data too caused the copy definition
to construct a second set of guarded byte values. A fresh offset commonly
added 996 retained terms. Projecting just the provenance, including at the
copy source, reduced that to 500. The original snapshot and range guard
still determine which pointer can reach the byte. A subsequent data load
selects its byte normally.

After the large run of concrete offsets, historical source summaries
dominated. Each full-pointer snapshot held rows for many objects. A copy
reads the common row and its own source object's row. One experiment
counted 8.37 billion target additions across 31 million provenance values.
Skipping repeated identical lists and guards sped those additions up but
still built rows that nobody read.

Instead, index the source objects used by historical edges and copies
once per graph, lazily at the first full-pointer snapshot. A source row
outside that index can never be read by collectSource. Include every
reader before caching the summary so that later copies from the same
snapshot also find their rows. This index is independent of the current
owners of the arrays. Offset-based arrays still use the common row.

## Checks

The new 32- and 64-bit test instruments a data lambda. Pointer discovery
retains both possible targets of a symbolic-length copy without evaluating
the data lambda. An actual byte load evaluates it and the solver checks
the result for every length. The no-evaluation assertion failed against
the #2581 library. A second test copies two different objects out of one
snapshot and replaces both live partitions before checking reachability.

## Matched progress

I instrumented #2581 with and without these changes. The query markers
count scalar cache misses starting at opaque call 76, as in #2581. Both
builds entered the same k = 3 base walk after k = 1. Times below are
seconds from process start. The sampler ran in both builds.

| Marker inside opaque call 78 | #2581 | With this change |
| --- | ---: | ---: |
| Start shared discovery | 118.23 | 89.64 |
| Query 900 | 159.86 | 102.80 |
| Query 2200 | 310.08 | 151.07 |
| Start emitting 267 shared rows | 494.62 | 156.04 |
| Query 2300 | 495.49 | 156.45 |

From query 900 to 2200, wall time fell from 150.22 to 48.27 s and the
number of retained terms added fell from 691,318 to 350,156. From query
2200 to shared emission, wall time fell from 184.54 to 4.97 s. Peak RSS
at emission fell from 2.27 to 1.55 GiB. Emission itself took 14 and 8 ms.
The projection alone reached emission in 318.29 s. It produced the same
284 graph rows and 73,740 edges at call 78 as the combined change.

Graph row and edge counts matched across the first 77 completed calls of
both sampled runs and across 85 calls against the control that retained
all historical rows and skipped duplicate lists. On the 32-bit vmwgfx
main2 control the first 77 calls also matched. At the 77th graph, peak
RSS was 3.78 GiB in both builds. The 32-bit stv090x control stayed at
k = 1 within 95 s in both builds.

The focused CTest runs on both #2581 and main (38cef6ff1) with these
changes each passed 698 tests. The
two existing KNOWNBUG runs of leak_bytes_uintptr skipped.

In clean runs limited externally to 600 s, both builds completed k = 1
and were still walking k = 3 without a verdict. Peak RSS was 2.50 GiB on
#2581 and 2.43 GiB with these changes. The instrumented build with the
changes finished the graph for call 87 at 503.3 s. The baseline remained
in call 78 when its measurement ended at 520 s.

Follow-up issues: none.

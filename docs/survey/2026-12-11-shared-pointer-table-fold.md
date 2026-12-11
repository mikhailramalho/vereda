# Pointer tables after byte-array storage

Issue #1543 concerns a bounded pointer-table read followed by an integer-to-pointer
round trip. The existing known-byte fold stopped at 1024 bytes. At 256 entries,
the generic byte-array load introduced an integer-provenance arm and range tests
over every exposed object even when the table contained only stored pointers.
Whole-pointer reconstruction preserves each selected object's relationship with
its address bytes and avoids those range tests.

## Byte provenance

Each reconstructed entry now requires all of its data bytes and the same constant
provenance on every byte. The array fold also rejects integer and garbage
provenance, comparing the encoded negative tags after sign extension. Bytes in the known-byte overlay take precedence over array bytes for
both data and provenance. Missing bytes, mixed provenance, symbolic provenance,
wrapped accesses and unresolved field routing retain the original load path.
The earlier known-byte pointer-table fold checks byte provenance consistently too,
so it cannot bypass this condition before the array-backed fold is reached.

The partial-overwrite regression saves one representation byte of a pointer as
an unsigned character and writes that integer byte back through a volatile
character lvalue. Its representation is unchanged, so the pointer stays valid
in defined C, but the model's final byte has integer provenance while the earlier
bytes have pointer provenance. The test exercises a known-byte pointer load and
then an array-backed load, and proves the pointed-to value is one of the two
stored values. Both ordinary twins and the integer-address regression remain.

## Reusing array scans

Array collection is cached by the immutable array term, retained with its cache
entry so an identity cannot be reused after the term dies. One scan indexes
constant stores by object and offset. Offset-indexed private arrays use object
zero in the map. A symbolic index or unexplained array remains a barrier; only
stores newer than that barrier are collected. A constant array supplies its
default value where available.

The cache uses the existing persistent byte trie. Repeated loads copy its root
and query the relevant object's bytes instead of scanning unrelated stores.
A new array version can reuse a cached ancestor and replay only its newer
constant stores, oldest first, sharing untouched trie subtrees. The cache holds
no path facts, load ranges, or known-byte overlay: each load applies its current
overlay and range separately. New writes produce different array terms, so they
cannot retrieve a stale view. The complete bounded domain is still required,
with enumeration bounded by the stored bytes rather than an arbitrary size limit.

## Store-chain cost

The cost fixture declares 2000 distinct two-element integer objects and a
two-entry pointer table. An initial bounded byte write can alias those objects
and the table, keeping their later bytes in shared storage. After flushing two
distinct table pointers, it makes 2000 constant-index stores to the other objects,
using volatile integer reads to flush their bytes, then performs 200 independent
symbolic-offset pointer loads. The table entries differ so a uniform known-byte
load cannot bypass the shared-array scan.

The measurements stop after walking and dumping SMT, excluding solving. All
three binaries use the same compiler options and dependencies: baseline is
unmodified revision 67e33ca21, reviewed is the original issue fix, and final adds
the provenance checks and cache. These are individual local measurements.

| Version | Walk (s) | Walk peak memory (MiB) |
|---|---:|---:|
| Before the fold | 43.311 | 2049 |
| Reviewed fold | 0.718 | 105 |
| Final fold | 0.619 | 108 |

## Probe reruns

The probes use eight reads, unwind one and a 20-second execution limit. Times
are seconds. Memory is the verifier's peak in MiB for completed runs; a tilde
marks sampled RSS for a killed run. F means FAILED, S means SUCCESSFUL, and T
means timeout. Verdicts are ordered baseline, reviewed, final.

| Probe | N | Baseline walk / solve / memory | Reviewed walk / solve / memory | Final walk / solve / memory | Verdicts |
|---|---:|---|---|---|---|
| obj | 16 | 0.022 / 0.051 / 46 | 0.023 / 0.051 / 46 | 0.024 / 0.075 / 47 | F / F / F |
| obj | 128 | 0.222 / 1.824 / 166 | 0.216 / 1.833 / 167 | 0.274 / 2.744 / 168 | F / F / F |
| obj | 256 | 0.743 / T / ~1493.5 | 0.376 / 3.373 / 275 | 0.487 / 5.105 / 273 | T / F / F |
| objU | 16 | 0.031 / 1.795 / 76 | 0.030 / 1.758 / 75 | 0.036 / 2.084 / 79 | S / S / S |
| objU | 128 | 0.586 / T / ~379.6 | 0.602 / T / ~381.5 | 0.636 / T / ~363.6 | T / T / T |
| objU | 256 | 1.502 / T / ~1782.6 | 1.272 / T / ~596.7 | 1.261 / T / ~591.3 | T / T / T |
| sub | 16 | 0.003 / 0.014 / 42 | 0.003 / 0.015 / 41 | 0.002 / 0.023 / 42 | F / F / F |
| sub | 128 | 0.009 / 0.014 / 44 | 0.009 / 0.014 / 43 | 0.017 / 0.015 / 44 | F / F / F |
| sub | 256 | 0.015 / 0.014 / 45 | 0.016 / 0.014 / 46 | 0.029 / 0.020 / 47 | F / F / F |
| subU | 16 | 0.004 / 0.142 / 48 | 0.004 / 0.140 / 47 | 0.006 / 0.168 / 48 | S / S / S |
| subU | 128 | 0.010 / 0.142 / 50 | 0.010 / 0.144 / 49 | 0.019 / 0.181 / 51 | S / S / S |
| subU | 256 | 0.021 / 0.142 / 51 | 0.016 / 0.145 / 51 | 0.031 / 0.181 / 53 | S / S / S |

The 256-entry counterexample completes with the final fold in 0.487 seconds
walking and 5.105 seconds solving; the baseline times out. The large successful
membership probes still time out, including the 128-entry case that already used
the older known-byte fold. Address-range recovery is no longer their limiting
encoding; their remaining solver cost needs a separate mechanism. sub/subU retain
the expected verdicts, similar memory, and millisecond-scale timing differences.

## Paired arithmetic controls

Three interleaved repetitions compare baseline and final binaries with the full
suite completed. The table shows medians. All 36 control runs give the expected
verdicts. Solve medians differ by at most 0.002 seconds, walk medians by at most
0.010 seconds, and peak memory by at most 2 MiB. There is no material solve-time
regression attributable to the pointer-load changes.

| Control | N | Baseline walk / solve (s) | Final walk / solve (s) | Baseline / final peak (MiB) |
|---|---:|---|---|---|
| sub | 16 | 0.003 / 0.014 | 0.002 / 0.014 | 41 / 42 |
| sub | 128 | 0.009 / 0.013 | 0.009 / 0.014 | 43 / 44 |
| sub | 256 | 0.013 / 0.013 | 0.013 / 0.013 | 46 / 46 |
| subU | 16 | 0.004 / 0.132 | 0.004 / 0.134 | 47 / 48 |
| subU | 128 | 0.009 / 0.139 | 0.009 / 0.137 | 50 / 50 |
| subU | 256 | 0.017 / 0.139 | 0.027 / 0.139 | 51 / 53 |

## Validation

The full LLVM 23 Ninja build succeeds. The four targeted regressions pass in
0.30, 0.36, 0.31 and 0.56 seconds. Native Clang builds with AddressSanitizer and
UndefinedBehaviorSanitizer agree with all four verdicts. The partial-overwrite
test is SUCCESSFUL in all three verifier versions; the final version retains
and proves its assertion through the fallback path.

The final binary's first alternating ctest half reports
`100% tests passed, 0 tests failed out of 2326` in 198.15 seconds, with three skips.
The second reports `100% tests passed, 0 tests failed out of 2325` in 149.35 seconds,
with four skips. Both finish within the 295-second limits: 4,651 invocations,
zero failures and seven skips. No quarter splits are needed.

Follow-up issues: proving the large-table reads safe (objU at 128 and 256 entries) is the solver cost of #1545.

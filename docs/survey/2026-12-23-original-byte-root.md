# Reuse the byte index before walking a flushed array

On main at 15dde4110 I sampled verifier CPU at 1 ms intervals. Straight
constant-index reads consumed 10.8–13.7% on the six neural tasks below.
In total they exhausted the 256-step select walk 384,768 times. In a
separate run the same number of reads recovered a stored byte or a
default in Memory::readOwn. The byte index already held the residual
root on 384,723 of those lookups. Each new offset still walked the top
256 stores to reach that root. Quadrupling both the select and redundant
store budgets increased median wall time on poly_128_128 from 3.91 to
5.81 s with unchanged solve time.

Keep the short select path until an unresolved concrete read needs an
index. Build it on the original immutable array, so later reads can
consult it before walking. A symbolic write hides older entries and the
default. A miss still goes through the ordinary select, which may skip a
store with a provably different object prefix. In that case the residual
array can still supply the byte. This uses the existing cache and its
rollback policy. Provenance reads and element arrays are unchanged.

## Matched measurements

GCC Release with LLVM 23, CPUs 10–19 on a shared host, medians of three
runs of each binary. The neural names omit the common suffix
`_thresh_3_unsafe.c-amalgamation.i`. I used the SV-COMP wrapper for
32-bit unreach-call on these and loop-acceleration/array_4.i, and 64-bit
unreach-call on hardware-verification-array's lazyMod unsafe arbitrated
FIFO n2d8w8. The two imported ESBMC controls used their default
27_exStbFb invocation and github_939's det2 incremental run. Walk time
sums the reported walks, including concrete probes. Peak RSS is in MiB.

| Task | Walk s, main → PR | Wall s, main → PR | Peak RSS, main → PR |
|---|---:|---:|---:|
| poly_128_128 | 3.787 → 2.855 | 4.31 → 3.30 | 175 → 163 |
| poly_64_64_64 | 1.774 → 1.271 | 2.20 → 1.70 | 121 → 105 |
| poly_1024 | 0.683 → 0.520 | 1.00 → 0.90 | 68 → 65 |
| poly_32_32_32_32 | 0.636 → 0.459 | 1.00 → 0.80 | 71 → 65 |
| poly_16_16_16_16 | 0.278 → 0.214 | 0.60 → 0.50 | 53 → 52 |
| poly_32_32 | 0.221 → 0.164 | 0.60 → 0.50 | 55 → 53 |
| github_939 | 2.076 → 2.027 | 3.50 → 3.40 | 323 → 322 |
| 27_exStbFb | 0.668 → 0.778 | 1.20 → 1.30 | 123 → 123 |
| FIFO | 0.139 → 0.138 | 3.30 → 3.20 | 122 → 122 |
| array_4 | 0.485 → 0.488 | 5.71 → 5.91 | 74 → 74 |

All verdicts matched. The neural solves took 6–11 ms on both builds.
The array_4 variation was in solving (4.942 → 5.100 s) and its profile
showed no read cutoffs. Five further alternating runs on one CPU for
27_exStbFb gave median wall times of 1.21 and 1.20 s.

Follow-up issues: none

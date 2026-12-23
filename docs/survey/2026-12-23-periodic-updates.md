# Periodic updates and preserved cells

The tiled frame proof in proveTile requires every access to be a write.
For mbpr2 through mbpr5 the prepared IR has direct load/store pairs preserving
the other lanes of the tile. These fail the all-store test even though the
loaded value cannot affect a check or any other computation. The fallback
frame proof only allows a single advancing cell per object.

The proposed extension proves a periodic set of replacement writes and
identity writes using the existing per-access guard and address proof. It
must find the last replacement even across modular address wrap. The expected
gain is four reachability tasks. The independent overflow checks in nr3
and nr5 need a separate investigation.

## Proof and scope

The frame probe accepts a full-width integer load only if its sole use
is the next memory access, a store in the same block under the same guard
at the same address. The existing proof checks every access against its
proposed lane at an arbitrary iteration and proves complete write coverage.
Each lane must always preserve its data or always replace it. The body
still runs all access checks. Every covered lane gets integer provenance,
including identity writes.

A complete pass through the address space moves a physical cell ahead by
one address period modulo the lane count. Starting at each replacement
lane, record how many periods back to look from each following identity
lane, stopping at the next replacement. These walks are disjoint. If the
last ordinal for a cell has no earlier replacement within the loop, the
cell retains its incoming data. This also works when the period and lane
count have a common factor. The proof uses no fixed lane count or probe
limit. Other loads and mixed-effect lanes keep the ordinary frame checks.

## Results

On main f6655fb9b and this branch I ran all 95 array rows with the brief's
wrapper and k-induction, a 60 s timeout, two CPUs per task and a 4 GiB
address-space limit. Correct results rose from 67 to 71, including the
same one expected FALSE. Neither run had a wrong verdict. Total wall
seconds summed across tasks were 1745.13 and 1490.28. Other jobs shared
the machine so small timing differences are inconclusive.

| Task | Main | Branch | Bound |
| --- | --- | --- | --- |
| mbpr2 | timeout | 0.40 s | 1 |
| mbpr3 | timeout | 1.60 s | 1 |
| mbpr4 | timeout | 0.40 s | 1 |
| mbpr5 | timeout | 3.51 s | 1 |

The array, summary, tile, nested and frame selection under the vereda
CTest label had 775 passes, 22 skips and no failures. Independent tests
use two changing 16-bit lanes around a preserved lane, an observed load
that must retain its effect, and an ILP32 wrap where a self-copy must
preserve a replacement from the preceding address period.

Follow-up issues: none

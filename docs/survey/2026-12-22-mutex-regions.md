# Region-aware mutex checks and narrow string lengths

A single symbolic array write previously forced all protected byte checks
into one bucket. Use the same complete-region distinction as the SC ledger,
with a single conservative bucket for unknown aliases. Only the accessing
thread's non-detach joins can exclude a conflict. Filter false conflicts
before building those expressions.

On 76baac707 the median walk across three paired runs fell from 298 to 201 ms
with a protected 180-element fill, a separate main-thread fill and one
symbolically indexed protected write. Host load varied. Both builds proved
the post-join check. These early runs preceded region assignment at the
collapse site, so they measured join indexing and false-conflict filtering
together. See the 2026-12-23 mutex partition retest for the separate effect.

A symbolic 256-byte terminated string reduced the
standalone SMT dump from 53,873 to 39,814 bytes. Walk medians stayed at 7 ms
with the same failure. The length mux uses only enough bits for its sentinel
and termination is a separate reduction.

Floating min/max retains NaN operand priority even if both inputs are NaN.
Use path facts when selecting saturation, as for ordinary overflow flags.
These encoder changes have no isolated timings.

Follow-up issues: none.

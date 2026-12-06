# Private stack accesses at fixed byte offsets

The #944 proof accepts direct private stack accesses but rejects GEPs.
This partial #941 extension follows [the benchmark run][run]. It adds only
constant single-index byte GEPs rooted in the same function's fixed alloca.
Each intermediate signed offset must stay between zero and the extent;
one-past is allowed only without access. Every scalar access must fit and
respect `commonAlignment(root alignment, offset)`. Indices must fit before
truncation; pointer and index widths must agree. LLVM flags prove nothing.
An iterative per-function numeric memo avoids repeated chain walks.

One nondeterministic raw-IR loop changes UNKNOWN to TRUE at bound one in
four configurations: 32/64-bit, MemSafety/MemCleanup. A real C union keeps
overlapping byte-offset accesses, but its aggregate allocation and lifetime
markers remain unsupported: all four C configurations stay UNKNOWN.

| Exact task audit | Base accepted | Head accepted | New accepted |
| --- | --- | --- | --- |
| Original 6,468 property/task pairs | 69 | 69 | 0 |
| Current changed variants, 56 pairs | 0 | 0 | 0 |

The original audit prepares 6,465 tasks; three known compiler failures stay
unproved. No expected-false task is accepted. Each task is prepared once
and both proofs inspect that IR. Source, YAML labels, property and include
blobs are checked at `55691fce` and current `033f2a20`; 51 changed original
inputs come from the canonical repository's pinned Git objects.

Own tests: 2,250 pass, four existing skips; active imports: 150 pass.
Controls cover prefix out-and-back, one-past access, huge/truncated indices,
alignment, lifetime, escape, index width and a 10,000-GEP chain. A small
eight-configuration BHHB outcome check completes all 32 endpoints with the
expected four gains, two preserved TRUEs and two preserved FALSEs. No
performance or SV/C gain is claimed. Globals, typed GEPs, pointer arguments,
memory intrinsics and lifetime handling remain outside this slice in #941.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301

# Excluding error calls through buffered formatting (#2001)

The call traversal used to require a pruned branch even when it visited no
error target. For unreach-call induction without an explicit maximum we
can report that simpler proof directly. This leaves bounded runs, formula
dumps and explicit induction limits on their existing paths. A trap ends a
path, so even following its successors is conservative. The proof retains
warnings for unresolved function pointers at the visited call sites.

The buffered formatter has an unsupported conversion arm in its general
dispatch. Admitting every variadic call would also admit unknown formats.
Instead the loader checks the linked formatter and its transitive callees
for program overrides and unexpected declarations. The analysis accepts
terminated literal formats with plain integer, character, string and percent
conversions and matching promoted operands. Output buffers can change, but
a scalar used in the proof has only direct accesses, no escaped address
and no stores in library models. Formats with %n and unknown conversions
continue through the ordinary verifier.

An override control found that even the ordinary integer output shortcut
could skip a program-defined vsnprintf calling reach_error. The shortcut
now needs the same loader check. Other controls exercise %n aliasing, an
unsupported conversion, both word sizes, a trap and an indirect call warning.

## Measurements

I compared 0e12bc2f8 with this change on SV-Benchmarks eb5dbd4c,
ldv-linux-3.4-simple, with LLVM 23.1.6, --incremental-bmc --k-induction,
the unreach-call property file, a 60 second wall limit including compilation
and a 4,000 MiB address space limit. Indices refer to the sample in
[the invariant-load survey](2026-12-16-invariant-global-loads.md).

| Index | Task | Before | After |
| --- | --- | --- | --- |
| 13 | 32_1 touchwin | timeout | TRUE 0.94 s |
| 40 | 43_1a wm8400-core | timeout | TRUE 1.14 s |
| 56 | 43_1a mtouch | timeout | TRUE 0.94 s |
| 59 | 43_1a altera_jtaguart | timeout | TRUE 1.12 s |
| 83 | 32_1 newtonkbd | timeout | TRUE 1.03 s |

Indices 40 and 59 needed no pruning. The others used invariant loads and
literal string formatting. Seven additional timeouts became TRUE in
0.63–1.05 s. They were 32_1 and 43_1a magellan and xtkbd, 32_1 mtouch,
43_1a touchwin and 43_1a newtonkbd. This includes the three examples from
#2060 without changing historical pointer handling in the inductive step.
The 241-task driver comparison contains these seven and indices 13 and 83.
The 43_1a xtkbd gain overlaps the separate historical-allocation work.

All twelve TRUE witnesses parsed as empty invariant sets with matching
source hashes, data model and specification. Both 32_1 and 43_1a
speakup_soft remained UNKNOWN at the unsupported conversion. Their format
comes from a mutable table.

Follow-up issues: #2070

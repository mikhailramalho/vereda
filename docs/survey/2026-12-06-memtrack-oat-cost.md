# Accepting #994's cost on uthash OAT test2-1

#994 shares leak runs across exits by prefix and folds roots under their exit
guard. That keeps uthash test7's formula linear in the bound, but on the
benchmark box it took OAT test2-1 from 52 to 160 CPU seconds and BER test2-1
from 159 to 113. Two follow-ups recovered most of it: a run with a single
arrival keeps that arrival's guard instead of a prefix interval, and heap-edge
predicates are folded under their exit guard as roots are.

Box, valid-memsafety, 300 s, median of three, all FALSE_MEMTRACK:

| Task | main 2cb2818a | #994 | + single-arrival guard | + edge folding |
|---|---:|---:|---:|---:|
| BER test2-1 | 159 | 113 | 112 | 94 |
| OAT test2-1 | 52 | 160 | 67 | 71 |

Locally, test7 stays about four times faster than main (OAT 16 against 69 s at
bound 105, JEN 20 against 74 s at bound 115) with 106 and 116 reach/rank pairs.

OAT stays about 36% slower than main, and that cost is accepted. The extra time
is one bound-5 query in which Bitwuzla runs 43 array refinement rounds instead
of 19. 94% of the extra lemmas concern the program's own byte memory at
uthash's HASH_FIND, not the leak graph, and Vereda builds the same selects and
stores in both cases. Encodings tried and rejected: a guarded if-then-else merge
of the exits, folding captured liveness, choosing arrays before reading data or
provenance, and fixing object bits inside guarded reads. Each made OAT or BER
worse, or timed out.

Follow-up issues: #1010

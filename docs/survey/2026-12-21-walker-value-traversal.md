# Walker value traversal and candidate snapshots

The four analyses now visit each value once and inspect each call
operand separately. Pointer flow rejects byval and inalloca forwarding.
Integer flow keeps its own rules for verifier builtins. A return follows
every direct call site. An indirect caller exposes the object and blocks
the integer-only and pointer-free proofs. Observation instead records an
escape, keeps exploring, and consults the program's indirect observations.
The provenance-only query retains its separate budget over uses.

Live candidate evaluation and base recording now use the same lookup for
header phis, fixed cells, globals and stack slots. Only live evaluation
can encode an otherwise missing immutable operand. Replay reads saved
terms and constants, validates widths and shares the modular range test.
Counted checks share reporting and path restriction after their individual
eligibility guards. Multi-property mode keeps the original path.

## Comparison with 4b0b214ee

The walker shrank by 77 lines. Across 69 paired fixture runs, all exit
codes, verdicts, printed property IDs, messages and summaries agreed,
as did the check and symbol counts in 377 walk reports. The sample covers
returned pointers, byval calls, address differences, induction candidates
and single, multiple and disabled checks. In check_calls_multi_property_fail
the same four failures appeared in multi-property mode, only division by
zero appeared in single-property mode, and unreach-call counted none.

The added repeated-argument test checks two buffers. Only the second
argument can reach an external call via the helper's return. At both
pointer widths both binaries passed the first assertion and failed only
main.assertion.2.

Follow-up issues: none

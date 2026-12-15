# Formatted I/O values and counts (#1803, #1802)

The bodyless call path mixed the effects of an opaque external with the
conversion summary. This erased a `%n` destination before deciding whether
output reached it, and followed pointer provenance in input character bytes,
which could erase an `sscanf` source just after `snprintf` wrote it. Runtime
format choices bypassed the conversion summary entirely. Integer input
assignments were independently havoced, irrespective of the source bytes.

Known library formatted calls now restrict generic effects to their stream
objects, reachable stream storage, and errno. Formats and input strings are
byte sequences, not roots of an opaque pointer traversal. Conversion stores
are applied in format order. The capture contracts distinguish a `%n`
destination from an address printed with `%p`, and conservatively retain
unknown contracts when a format cannot be resolved structurally.

Runtime format pointers are split into their guarded alternatives and read
from the current memory. Each resolved format has its own guarded conversion
effects. A genuinely unresolved format ends UNKNOWN instead of inventing
writes through all variadic pointers. Integer output counts retain symbolic
widths and precisions, digit counts, signs and prefixes. Count arithmetic is
wide enough to detect an unrepresentable printf result before the next
conversion. Output failure preserves the incoming destination.

Buffered integer formatting has a byte summary for literals, integer and
narrow character conversions, and `%n`, with flags, widths, precisions,
length modifiers and truncation. It writes actual digits into memory and
preserves bytes outside the written prefix. The destination extent bounds
the stores, not the numeric values or the verification bound. Other buffered
conversions continue through the C model. Unknown C-model conversions refuse
rather than silently disappearing. The shared formatter is inlined into its
entries and dead branches are removed, so a nonallocating entry has no
unreachable allocation-failure calls in its call graph.

String scanning interprets integer and narrow character conversions from the
actual source memory. Whitespace, literals, suppression, field widths,
radices, signs, integer lengths, scansets, `%n`, matching failure, EOF and
partial assignments share one cursor. Integer accumulation uses the target
representation: defined C scanf inputs must have a representable result.
Mixed integer formats containing an unmodelled conversion refuse rather than
havoc the integer result. This does not claim support for every scanf
conversion or an arbitrary symbolic format byte sequence.

Private variadic frames now carry the actual noncapture contracts for their
va_list objects and va_start/end. Induction admits stateful variadic
intrinsics only for private callee-local lists; lists surviving in the loop
header remain refused. The new buffered summary avoids unwinding formatter
implementation loops while retaining their actual byte effects.

The issue programs and false twins are regressions in both ILP32 and LP64.
Additional pairs exercise dynamic widths and precisions, mutable format
buffers, truncation, prefixes, length modifiers, suppression, matching
failure, EOF, multiple assignments, strings and scansets. The existing
`printf_n_symbolic_digits` proof is promoted from FUTURE.

Native ASan/UBSan runs agree with the safe and false expectations in LP64.


Follow-up issues: none

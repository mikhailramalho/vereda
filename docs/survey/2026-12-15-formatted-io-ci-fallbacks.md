# Formatted I/O eligibility and inherited checks

The imported CI failures exposed three distinct problems in the formatted-I/O
summaries. The precise scanner rejected mixed conversions and sources without a
finite extent instead of retaining the established conversion-sized havoc.
Eligibility now validates the complete format before any effects, and unavailable
byte decoding returns to that model. The exact scanner also requires a known
terminator: an object boundary must not become an invented EOF. Exact byte decoding
uses the existing string-read domain, rather than traversing a potentially enormous
enclosing object. Symbolic cursors use the existing symbolic string-read domain;
concrete cursors can use the full string-read domain.
Printf also retains the previous demand for a terminator search when another
conversion follows; calculating an unused return must not add an eager search of
an entire dataset. Outside the exact domain the conservative model remains
available; no elapsed-time or test-name decision selects it.

More accurate library effects also exposed an existing limitation after an invalid
access. In multi-property mode, a null destination with a very large strncpy
padding length reached a bulk fill refusal, hiding checks already collected.
Oversized static output fields also decline the integer summary before effects,
retaining the C model’s overflow result.
Constant fills that exceed the byte representation now use the existing symbolic
range representation. This preserves the memory effect and the preceding
violation without abandoning the walk. The integer output summary likewise uses
ordinary first-byte and last-byte store checks for each contiguous output range,
retaining their property identity and diagnostic when replacing the formatter loop.

Two imported assertions were safe despite their historical failure expectations:
sscanf of a short string preserves the untouched suffix of a zeroed buffer, and
an integer conversion writes the selected array element. Vereda now proves both,
so they are FUTURE with that verdict recorded; their imported expectations stay
as ESBMC wrote them. False twins check the opposite assertions and have native
counterexamples.

New regressions cover mixed conversions, runtime argument strings, their untouched
neighbours, nonliteral formats, symbolic destination indices, and continuing after
an invalid bulk fill. Sanitizer runs cover both data models and agree with the
safe and failing expectations.

The eleven named imported tests were compared with main and the original branch.
The final formatted-I/O selection passes all 549 entries, including the new
regressions. All 6,861 distinct Vereda-label entries
have passing or expected-skip results after replaying the unfinished entries from
the bounded suite runs. All 20 CI guard mutations are caught. The threading test
retains main’s unsupported-threading result; no thread interleaving proof is claimed.

Follow-up issues: none

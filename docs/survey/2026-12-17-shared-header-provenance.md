# One provenance analysis for induction headers (#1782)

The [original comparison](2026-12-13-arbitrary-loop-headers.md) in #1798
covered 706 rows and reduced step refusals from 93 to 33. Safety induction
already uses the may-write union over the loop and all direct callees.
[Ranking transitions](2026-12-14-shared-loop-header-transition.md) and
[bounded termination tails](2026-12-16-bounded-header-havoc.md) now share
that header builder. Bounded tails still need the exposure check that
keeps escaped objects on concrete unwinding and the list of direct stores
for affine prefix certificates.

The old tail scan still traversed stored expressions twice to classify
copied initialisation and provenance. Neither result reached the walker.
Remove both traversals and the unused scalar and assembly classifications.
Test provenance on the shared header analysis, where it controls whether
the callback closure can bound writes. An unresolved argument at the loop
owner still widens the footprint independently of stored values.

Moving the tests exposed a discrepancy. A fresh floating-point scalar was
classified as a possible new pointer edge solely because of its type.
Apply the existing scalar provenance proof to floating-point stores too.
The proof visits every relevant actual and return. A load or a pointer
converted to an integer and bitcast to double still prevents narrowing.
Transfers and aggregate stores keep the conservative treatment.

## Comparison against 1ee3c4ce3

At both widths the new callback test goes from UNKNOWN through bound
three to a proof at one. The callback receives the address of a freshly
written float. An unrelated volatile local stays at seven. The negative
control checks the float itself three iterations after the call. Both
builds find the violation with a bound limit of six. Both widths of the
four existing callback frame and reachability tests agree as well.

For a separate sample use sv-benchmarks eb5dbd4c217 and the first 30
lexicographically sorted c/loops YAML files with an unreach-call property
and a matching .c file. Use the YAML width, incremental BMC and k-induction
with maximum bound three and a 12 second wall limit per run. Both builds
return 10 SUCCESSFUL, 8 FAILED and 10 UNKNOWN on identical tasks. lu.cmp.c
and n.c24.c reach the deadline on both. This sample does not repeat the
original 706-row measurement.

Follow-up issues: #1922 (formatted I/O contracts), #1898 (callback reachability).

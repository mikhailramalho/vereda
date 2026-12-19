# Threaded streams in defined globals

A linked program owns the definition of a global regardless of C linkage. Under
the memory model, outside code obtains an object address only when the program
exposes it. The threaded opened-stream scan already follows all direct loads
and stores and rejects any other slot user. Requiring internal linkage therefore
rejected sound summaries after a translation-unit split.

Accept initialized definitions, excluding externally initialized globals, and
retain the complete address-use and stream-provenance scans. Declarations and
escaping slots remain unsupported. No stream representation becomes observable
through this change.

The same reasoning applies to compiler-retained descriptors in the walker's
exposure check, constant retention chains and format tables in reachability,
read-only cells in source invariants, and nonescaping scalar cells in octagons.
Each has its own complete use audit. Source declaration and debug-name matching
still uses linkage to establish symbol identity across translation units.

Six C regressions cover the five external-linkage twins and a stream slot whose
address is retained by another global. Both pointer widths are checked. Native
ASan/UBSan executions check ordinary successful opens; a failing-open harness
also exercises the null-stream counterexample. These sanitizers do not diagnose
data races.

The five original tests keep their verdicts under the metamorphic split
transform at both widths, and the retained-address test stays UNKNOWN.

Follow-up issues: none

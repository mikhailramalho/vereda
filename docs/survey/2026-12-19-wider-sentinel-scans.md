# Wider stable-sentinel scans

The existing certificate already recognizes filtered exits and pointer-width
indexed odd-stride scans. This change extends pointer recurrences to odd byte
strides in either direction. The continuing edge must dominate the latch and
exclude the sentinel value. The termination argument is the in-bounds
assumption the termination property permits, not the sentinel: the pointer
moves to a new address every trip, so it leaves any finite object after at
most the object's size. A stride that skips the sentinel, or a reverse scan
whose only zero lies above its start, is proved for the same reason (the
program can only run on by reading out of bounds). The sentinel, provenance
and write checks below narrow which loops are accepted; none of them is what
makes the answer right. The argument does not assume absence of signed
overflow.

Caller provenance now follows byte offsets to the allocation, allowing reverse
scans that start at its far end. A zero installed through byte offsets is a sentinel even at an interior
offset of a dynamically sized allocation, under the in-bounds-access assumption.
SSA freezes the stored offset; the certificate does not require its expression
to remain unchanged later. Copy writes
are checked against allocation identity after removing offsets from both actual
arguments; passing two offsets of the same allocation cannot establish disjointness.

A transitive body audit admits calls that cannot write memory, including scalar
helpers and previous read-only scans. Unknown declarations, indirect calls, operand
bundles and all writes are refused. This audit establishes preservation only;
the ordinary termination analysis still has to prove the helpers terminate.
Sequential loops within the scan retain the original whole-function write audit.

Regression sources cover reverse scanning, scalar calls, filtered exits and scan
composition. Native ASan/UBSan executions use deterministic definitions of verifier
nondeterminism. Leak detection is disabled because the sandbox prevents its ptrace
operation; address and undefined-behavior instrumentation remain enabled.

In the requested paired sample, the extension newly proves mixed and reverse
strcat, reverse strchr, reverse strcmp, mixed and reverse strcpy, and reverse
strlen. Two additional comparison gains, the numeric rotation and Harris helper-cell
examples, use pre-existing checkout certificates and are not attributed to this
change. The comparison uses the supplied main binary in its build directory
with its adjacent library models. Every task uses termination with k-induction,
a 120-second deadline and an 8 GiB address-space cap, with at most three verifier
processes and affinity restricted to the requested eight CPUs. The selected
60 rows contain all 36 termination-15 rows and the first eight rows from each
of the other three requested families, preserving TSV order within each family.
The input TSV actually contains 120 eligible rows, so this deterministic sample
resolves the request's stated 60-row limit without expanding the sweep.

The complete 60-task comparison changes 4 TRUE, 24 UNKNOWN and 32 timeouts
to 13 TRUE, 16 UNKNOWN and 31 timeouts. No FALSE answer or regression of a
previous TRUE is observed. All three new regressions change from UNKNOWN on
the supplied main binary to TRUE.

The final focused CTest run reports 100% tests passed, 0 tests failed out of 27;
12 pre-existing FUTURE entries are skipped. All three added regressions pass.
Both broad alternating CTest shards hit the requested 295-second deadline and
are incomplete. Temporary-file cleanup across PID namespaces disrupted an
initial after sweep and the concurrent libm test; isolated scratch directories
remove that interference, and the isolated libm rerun passes. Native replay
failures from an initial outer address-space limit disappear when that limit
is removed from sanitizer executions. The source-invariants timeout passes on
an isolated rerun; the native sequential-consistency test remains unverified
following its timeout. No full-suite pass is claimed.

Follow-up issues: none

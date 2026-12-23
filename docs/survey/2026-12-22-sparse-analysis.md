# Sparse expressions and repeated control-flow analyses

Affine right sides retain only nonzero terms. The homogeneous coordinate
stays last, an empty expression means zero, and an absent expression still
creates a free direction. Evaluate simultaneous assignments before updating
any of their coordinates.

Intervals cache each predecessor's trailing tracked loads up to the first
potential write in reverse order. Intersect them in original order. On a
direct Release intervalCandidates probe with 6,000 loads of one scalar before
a loop, three paired runs against bb678c23e took a median 1.275 s before and
7.07 ms after. Both returned zero candidates. The probe isolates repeated
suffix scans, without timing compilation or solving.

Octagons index explicit rows by endpoint. Copies also visit the source
itself. Addition and subtraction retain the full scan when strides can round
intermediate arcs. Each function includes externally clobbered globals once.
Termination skips the second proof clone without static entry cells and stops
discardable raw probes on an unbounded result. The original audit still
visits the full reachable program.

The local focused suite passed 1,601 cases and skipped 63. A 6,000-addition
control produced identical prepared IR. No separate speedup was measured
for affine, octagon or termination changes.

Follow-up issues: none.

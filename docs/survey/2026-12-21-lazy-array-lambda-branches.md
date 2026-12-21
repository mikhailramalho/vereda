# Construct array lambda branches only when needed

Range writes and loop summaries previously selected the underlying array before
checking whether the write covered the selected index. Initialisation lambdas
also constructed both sides eagerly. The callbacks now test folded guards before
constructing either selected value. Symbolic guards retain both branches.

Initialisation overlays have a valid previous array, including when that array
is constant. Supplying it as lambda metadata and using exactly the complement
of the write guard as the miss predicate lets selects bypass unrelated overlays.
The root constant initialisation array needs no underlying array or miss predicate.
This was an optimisation gap, not a missing semantic fallback.

For range writes, let G be object equality and unsigned offset difference less
than length, W the byte or provenance the write stores, and B the previous
array. Both versions denote W(j) when G(j), and B[j] otherwise. Element assembly
and modular offset arithmetic are unchanged. The element havoc path is unchanged.

For summaries, G additionally checks the iteration count, byte within stride,
and the iteration's stored predicate. Both data lambdas return the extracted
iteration value inside G and the previous data outside G. Both provenance lambdas
return integer provenance inside G and previous provenance outside G. A previous
integer provenance makes the old short circuit equivalent as well. Rejecting an
index outside the geometric range before evaluating the iteration preserves this
conjunction; an iteration still must be evaluated when its stored predicate is
needed. Provenance avoids extracting a data byte it does not consume.

For object initialisation flushing, both versions return the object's default
flag for its object and the previous flag for all other objects. For initRange,
both return the given flag within the object and unsigned byte range, and the
previous flag elsewhere. For copyInitRange, both return the source's previous
flag at the corresponding displacement within the destination range and the
previous destination flag elsewhere, including overlapping ranges. For the
header havoc initialisation overlay, both return the replacement init array for
the selected object and the previous init array for all other objects. Every
new miss predicate proves exactly the latter case. No root array is invented.

The regression cases read both boundary bytes, interior bytes, and unchanged
bytes on either side, with safe and failing properties in both pointer widths.
The globals cases also check initialised contents without any range update.
Native address and undefined behaviour sanitizer checks use a terminating error
handler; leak detection is disabled because the execution environment disallows
LeakSanitizer's tracing operation.

All 16 new CTest cases and their native sanitizer checks passed. The 35 local
sample verdicts agree with an unmodified HEAD control. Two differences against
the older main binary reproduce in that control and predate this change.
All six SV-COMP sample outcomes agree between main and the branch.
Local sample SMT assertions/bytes: control 43/135754,
branch 43/134602. No reliable speedup was established.
Both full CTest shards reached their controller timeout; ten integrations were
retried successfully after fixing inherited sanitizer memory limits, and the
native concurrency integration passed uncapped. Detailed measurements and
unexecuted-inventory limitations are recorded in the review report.

Follow-up issues: none

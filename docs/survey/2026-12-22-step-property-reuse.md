# Keep property-first results within one inductive decision

The ordinary step sometimes checks safety before investigating its
hypotheses. A successful property pass previously checked the same safety
claims again in the full decision. Retain only Holds statuses from an
undeferred, nonabstract decision. Solve everything else in original order
and map both the verdict pointer and statuses back to the walk before
the candidate sweep. An exact retry, new bound, refinement or replacement
of the solver never receives the temporary statuses.

Candidate membership now uses a bit per check with missing indices omitted.
Entry obligations remain a separate lookup. After reporting and suspending
refutations in reverse order, compact candidates and evidence in the same
stable order. For C candidates, N checks and R refutations, classifying all
checks drops from O(CN) to O(C+N), and deletion from O(CR) to O(C+R).

On kinduction_property_first_safe.c, comparing 98d570955 and this change
with VEREDA_TRACE_QUERIES=1, both widths make one reach_error query
instead of two and retain all three invariant queries. Both report TRUE
at k=1. Across twelve alternating pairs per width with the same LLVM 23
bitcode, median total step query time went from 8.96 to 8.42 ms at 32 bits
and 7.18 to 6.66 ms at 64 bits. The query counts are the reliable signal
at these short runtimes.

Follow-up issues: none

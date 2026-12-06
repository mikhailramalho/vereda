# Fortified length-bounded string copies

Added strlcat, wcslcpy and wcslcat models and the four glibc fortified
l-copy wrappers in models/string.c. The wrappers abort through __chk_fail
when the requested count exceeds the supplied destination count, before
reading either string. Wide counts are in wchar_t elements. Concatenation
sizes the source first, skips the destination at size zero, and scans at
most size destination elements. An unterminated destination within that
bound is left untouched and contributes size to the return value.

Native checks used glibc 2.42 and LLVM 23 clang at -O2 with
-D_FORTIFY_SOURCE=2, also with AddressSanitizer and UndefinedBehaviorSanitizer.
Empty and nonempty sources matched the assertions for fitting copies,
truncation, zero and one capacities, untouched suffix elements and bounded
unterminated destinations. All four wrappers printed the glibc buffer
overflow diagnostic and aborted when destlen was smaller than n; at
equality they returned and reached the deliberately failing assertion.
nm confirmed references to all four _chk symbols. Leak detection was
disabled because LeakSanitizer cannot operate under this host's tracing.
Native programs and binaries remain in the ignored build directory.

Nine regression files cover these behaviors at both pointer widths,
including wrong-return and reachable-assertion controls. All 30 new runs
pass. The proposed header-redirect tests were omitted: --dump-ir-only with
vereda.py and LLVM 23 clang retained calls to plain strlcpy and strlcat,
rather than the fortified symbols, for both functions. Native optimized
builds of those same source programs did redirect and abort on oversized
counts. No front-end changes were made to force redirection.

The required Ninja build passed. The full Vereda suite completed in 97.13
seconds with 2,279 tests passed, four expected skips and zero failures
(2,283 registered runs).

Follow-up issues: none. That vereda.py's flags do not trigger the header
redirects is how the front end works today; preprocessed inputs that
already call the _chk symbols now get these models.

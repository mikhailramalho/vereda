# Validate explicit-search failures at their discovered bound

The explicit-state search used the same refusal for unsupported code and a
reachable error. After finding an error, the driver therefore restarted BMC
at bound 1 (#1067).

An optional output now distinguishes a failure-depth hint from the existing
reachability proof. Only unreach-call requests the strict failure search after
the legacy proof declines. Empty input classes, startup callbacks, unsupported
calls and poison-producing comparisons cannot supply a hint. The driver aligns
the bound to its requested step and cap, then uses ordinary BMC, including all
prefix checks, solving, property ids and traces. The hint never reports FALSE.

A four-state example now checks only bound 4 instead of bounds 1 through 4.
Both runs report the same FALSE_REACH, main.assertion.1 and source location.
A maximum bound of 3 still gives UNKNOWN; step alignment, other properties and
fixed --unwind behavior are unchanged. Native ASan/UBSan execution reaches the
error after four inputs. This is fewer validation attempts, not a timing claim
or an answer beyond the requested bound.

Issue #1067 remains open for recording and fixing the complete input path.
This slice validates through the existing symbolic walker instead.

Four focused tests pass, including eight CLI routing scenarios. The own suite
passes 3,714 tests with five existing skips, and 20 active scalar input,
assume and switch imports pass under their original flags.

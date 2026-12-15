# Exact decimal stdio round trips (issue #1802)

The reported program is safe: n starts at zero, increments only below five,
and is printed into a buffer large enough for its decimal representation.
Scanning that representation assigns the same integer to m. Main nevertheless
reports FAILED at the first iteration because its scanf summary chooses the
assignment count and destination bytes independently of the input string.
This is an abstraction counterexample, not an integer overflow or a change
introduced by issue #1798.

## Exact specialization

For a complete constant format "%d", calls to the library's sscanf (including
glibc's isoc99 and isoc23 names) are redirected to a nonvariadic C model. User
function definitions and all other formats retain their existing handling.
This is a syntactic semantic domain, independent of solver cost or elapsed time.
The model skips C-locale whitespace, reads an optional sign and decimal digits,
and assigns only after at least one digit. Empty input after whitespace returns
EOF; a matching failure, including a sign without digits, returns zero and
preserves the destination. Successful conversion returns one. Accumulation
checks the signed destination range before multiplication and handles INT_MIN
without signed overflow. A reachable out-of-range conversion reports UNKNOWN.
Outside the known C character and numeric locales, the existing conservative assignment-count
and destination-value summary is retained. No path is assumed away. A solver-proven infeasible
unsupported branch is pruned, including in induction.

The scanner retains the library string contract checks on both source and
format, including the terminator after an unconsumed suffix. Destination writes
remain ordinary stores with the existing lifetime, bounds and null checks.

Removing the spurious counterexample first exposed an independent obstacle:
induction rejected the general snprintf formatter's call tree because of its
variadic frame. The complete constant "%d" format therefore also selects a
nonvariadic snprintf model. It emits the decimal digits directly, with unsigned
magnitude arithmetic covering INT_MIN, and implements the supplied bound,
terminator and would-have-written return value exactly. Its ten possible
magnitude digit positions are expanded explicitly so a symbolic value consumes no user loop bound. This retains the existing
formatter's bound-independent digit emission. It allocates no scratch
buffer and makes no assumption about the relation between subsequent calls.
The relation follows through ordinary byte stores and loads, so intervening
writes to the source cannot invalidate an invented round-trip shortcut.

The induction effect analysis classifies the locale queries and the scanner's
unsupported marker as writing no memory. The locale queries read the existing
character and numeric locale state; the marker terminates verification when
reachable. Treating them as opaque writes would havoc unrelated storage and spuriously lose the known
C locale at the induction header.

## Validation

The regression pair uses the original saturating loop with a bound of five;
the unsafe twin checks m <= 4 and fails when n reaches five. Both are registered
for 32-bit and 64-bit k-induction. A further test covers empty input, whitespace,
matching failure, signed limits, zero, leading zeros, trailing text, snprintf
truncation, a zero-capacity null destination, and INT_MIN round trips.

Native ASan and UBSan runs at 64 bits agree with the test expectations over
1000 loop iterations. System clang also builds the 32-bit sanitizer binaries,
but the execution sandbox rejects native i386 execution with SIGSYS. Running
those same binaries under qemu-i386 agrees with the expectations. Leak checking
is disabled because the sandbox prevents LeakSanitizer's process inspection;
address and undefined-behaviour sanitizers remain enabled. This does not
establish native 32-bit execution.

A comparison of 58 relevant configurations against main finds four corrected
false failures (the new safe tests at both widths), 32 unchanged FAILED verdicts
and 22 unchanged SUCCESSFUL verdicts. No wrong or lost verdict appears in that
sample. The nine focused ctest entries pass, including the existing low-bound
printf digit test and the library string-contract test.

Both requested ctest label halves completed 3252 of 3253 selected entries
before the prescribed outer guard expired. The first recorded 3139 passed,
112 skipped and one failed; the second recorded 3140 passed, 111 skipped and
one failed. Each left an existing FUTURE accumulator variant unfinished. The
failures were native sanitizer fixtures inheriting the verifier address-space
cap; both pass when native execution is exempted, with verifier subprocesses
still capped. Full completion of those FUTURE entries and native i386 execution
remain unverified in this environment.

Other scanf conversions still use the pre-existing nondeterministic summary.
An exact general scanf engine would require format parsing, input-item and
assignment state, suppression, widths, length modifiers, literal matching,
scansets, floating conversion, positional arguments, and locale support. That
is a separate mechanism; this change does not claim those conversions exact.

Follow-up issues: exact input-dependent models for the remaining scanf functions and formats, and non-C locales; explicit diagnostics for unrepresentable scanf results; native i386 sanitizer validation and completion of the existing accumulator FUTURE tests.

# Preserve formatted I/O answers and conversion cost

The review twins exposed three different costs of making formatted values precise:
refusing a format that memory no longer represents as constant bytes, generating
wide decimal divisions for each output position, and asking the solver to prove
that scanning those digits inverts printing. They also exposed a missing relation
between a stream call's return value and its `%n` stores.

Mutable formats now decode finite byte choices under their guards. When a byte
remains arbitrary, the call retains the existing opaque destination havoc instead
of refusing. This preserves counterexamples available before the value model,
while the finite-choice twin also becomes provable. The grouping flag is accepted
by the buffered C formatter. C numeric locale output remains exact; other locales
use bounded nondeterministic text and a shared length, including empty output,
truncation, overflow and subsequent `%n` effects. No particular environment locale
or separator is assumed.

Buffered decimal output now shares successive digit quotients. Digit lengths
select the highest satisfied radix threshold instead of adding wide Boolean
comparisons. A 64-bit decimal
magnitude is split at powers of one billion, leaving only two wide divisions and
32-bit digit arithmetic, as in the existing C formatter. The LP64
`printf_decimal_64_false` comparison is 2.17 seconds against main's 2.29 seconds,
in place of the review's 44.3 seconds.

A complete single integer conversion also records its inverse. The record carries
the input value, format, execution guard and every byte of the resulting object
suffix. An identical scanf format may reuse that value only if its source has the
same extent, every byte still matches, the printing guard holds and the given
buffer bound could hold every value of the integer type. The regular store checks
remain. This is a semantic summary of print followed by scan, independent of value
bounds and run time. Aliasing writes, path merges and memory havoc cannot retain
a record whose bytes changed. The new mutation twins exercise this requirement.
The unconstrained signed-int twins now finish in about 0.3 seconds, proving the
safe case and finding the false case; both previously exceeded 120 seconds.
Constrained byte and induction roundtrips retain their answers.

Stream printf returns now use the same accumulated count as `%n`. Failure before
a count store implies a negative return. Successful calls preserve the dependence
on dynamic widths, precision and integer values. Finite narrow strings count their
first zero byte, so the string-count twins share this relation too. A bounded
count introduced for other conversions is reused by later count stores and the
return rather than being independently sampled.

The review's thirteen programs are regression tests in both data models. Four
additional programs cover an arbitrary format byte and alias mutation of a printed
integer, plus locale-independent empty grouped output. Their sanitizer executions agree with the intended safe and false
properties. The locale counterexample uses an environment with digit grouping;
the test itself does not depend on an installed named locale.

Validation compares all printf/scanf tests and the changed formatted-I/O cases
against main, plus the full Vereda label and the guard mutation gate. Detailed
per-test verdicts and timings are recorded in the review report. All 6,845
Vereda-label entries have passing or expected-skip results after replays; all
20 guard mutations are caught. The 378-run main comparison loses no proof.

Follow-up issues: none

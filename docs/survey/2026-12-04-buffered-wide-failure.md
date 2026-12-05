# Buffered wide conversion failures

Issue: #902. Base: `25febe36d7aedef77d4ed599212eefa073e4e3b8`.

The buffered formatter narrowed wide characters to bytes and continued
past encoding failures, including later %n stores. It now carries a
failure flag separately from the number of bytes emitted. A failed wide
conversion stops the format scan; snprintf/sprintf and their va_list
forms terminate the valid stored prefix and return -1. Earlier %n writes
remain in format order, including ones that alias a later wide input.
Allocating asprintf/vasprintf retain their previous formatter path; their
allocation/error ordering remains outside this fix and is tracked by #939.

Only actual conversion-failure branches set errno to EILSEQ. Successes,
including ASCII and zero-byte tags, preserve the incoming errno. Native
C and C.UTF-8 controls cover both outcomes; a false errno assertion catches
the missing-effect case even when guarded by a negative result.

The model queries the existing locale state only when a wide conversion
is reached. The new intercepted __vereda_c_locale helper returns the same
expression as bodyless printf reachability: the volatile C-ctype flag
combined with the walker's conservative unknown-external-call state.
No second locale state is added. The private flag alone is insufficient:
unknown external calls can change the real locale without being passed
that private model object's address. Narrow conversions do not query it.

ASCII, including scalar L'\0', retains its exact byte and count after a
locale request, matching the existing walker abstraction. Initial C-locale
non-ASCII conversions fail, except glibc's zero-byte Unicode tag block.
After a possible locale change, non-ASCII characters retain both failure
and a complete conversion of at most MB_LEN_MAX bytes; encoded bytes and
lengths remain nondeterministic. Precision admits complete modeled
characters, while a bounded destination can truncate stored bytes.
This is an overapproximation, without exact UTF-8 or repeated-conversion
correlation; #937 tracks that precision work.

## Native semantics and controls

Native tests use glibc packages libc6:amd64 and libc6:i386, both
2.42-0ubuntu3.1. The inspected
[glibc source](https://github.com/bminor/glibc/tree/glibc-2.42) is commit
`d2097651cc57834dbfcaa102ddfacae0d86cfb66`, specifically
`stdio-common/vfprintf-internal.c`'s converted-wide-string helper and the
wide-character conversion in `stdio-common/vfprintf-process-arg.c`.
The prefix details below describe this glibc behavior, not a universal
C-standard requirement for output after an encoding error.

A failed wide string emits none of the failing conversion piece; earlier
full 256-byte C-locale pieces remain. With right alignment, a nonnegative
precision causes the measuring pass to detect an error before padding or
text. Without precision, that pass returns a size of -1 and glibc writes
width + 1 spaces before the later conversion fails. Left alignment adds
no final padding after failure. Unknown-locale failure prefixes remain
conservative because complete multibyte pieces can be shorter than 256
bytes. The model never relies on a partially converted logical character
to meet a precision bound.

The native C controls cover all four non-allocating APIs and %n ordering,
a null skipped %n target, zero/one-byte destinations, zero and boundary
precision, right/left padding, full-piece prefix retention, an earlier
%n changing the wide source, zero-byte tags, and negative return values.
C.UTF-8 controls cover exact ASCII and scalar-NUL output after a locale
request; false controls show that non-ASCII conversion can reach %n after
a locale request or an unknown external call. LP64 and ILP32 positive
controls pass. The main and errno positives also pass ASan/UBSan on LP64 with
leak detection disabled. Four native false assertions abort as expected.
The existing bodyless tag/NULL-count control faults natively and reports
a NULL write in Vereda, confirming the shared tag classifier reaches %n.

The sizing/output passes of asprintf already replay %n effects twice.
A native-backed counterexample aliases a count store into its wide source:
main and this candidate both report FAILED, while native glibc passes.
It is retained as a KNOWNBUG regression and tracked by #936. No broad
rewrite of allocation sizing or formatted I/O is included here.

An initially rejected allocating-wrapper change returned at the sizing
pass's encoding error, excluding allocation failures during output growth
before later conversions. Native malloc/realloc fault injection on both
ABIs demonstrates the missing execution: for a 300-byte field, a count
store, then an invalid wide string, native returns ENOMEM with both count
targets untouched. With allocation available it reaches the first store,
then returns EILSEQ with the later target untouched. The rejected model
proved that every negative result had EILSEQ and the first store occurred.
The final model restores the base allocating-wrapper body and conversion
path, retaining encoding and allocation-order KNOWNBUGs under #939.
Source comparison verifies the vasprintf body is identical to base except
for a null formatter argument selecting that legacy path. Narrow asprintf
compatibility controls pass on both builds, and all three allocating
KNOWNBUG verdicts match base.

## Correctness validation

The exact base is rebuilt with the same CMake cache and flags, including
the separate models target, then saved with both model bitcode files.
Both changed sources are restored and the candidate is rebuilt before
final tests. Raw base/head non-allocating controls show the positive error
checks change FAILED to SUCCESSFUL. The false count assertion changes
SUCCESSFUL to FAILED. The allocating alias limitation stays FAILED on both.

The final focused selection, including legacy compatibility controls, has
33 configurations: 30 passed and three expected KNOWNBUG skips, in 2.15 s.
The full Vereda selection has 1,978 tests: 1,974 passed and four skipped, in
122.33 s. The imported printf/format selection has 75 tests: 42 passed and
33 skipped, in 3.52 s. There are no failures. Builds and correctness suites
use CPUs 30-39 with at most eight workers, before any timing. The errno
regression uses unwind 20 to cover the full 16-byte unknown-locale encoding
bound. Sources, binaries and model bitcode are frozen through each
measurement stage.

## Fixture revisions and measurements

The actual workflow default is SV-Benchmarks
`55691fcec091b80732d047a59aca1a37ac2453c8`, fetched from
`https://gitlab.com/sosy-lab/benchmarking/sv-benchmarks.git`. The official
remote's symbolic HEAD is `033f2a20c9384f79225e98d060a7b3719d5a66e7` on
2026-12-04. Issue #902 is a native library-contract reproducer, rather than
a task tied to an SV-Benchmarks revision. No fixtures are edited, and no
new complete SV-COMP task result is claimed.

The historical 18 guardrails retain their existing inputs and flags at
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25`. The additional buffered-output
watchlist covers narrow/symbolic sprintf, both long-double ABIs, va_list
output, locale-changed ASCII under both ABIs, and the new failure controls.
Paired runs alternate order by configuration, with at most three workers
on CPUs 30-32 and a 200 s wall cutoff. Historical guardrails use a
6,000,000,000-byte address-space limit; the watchlist uses 4 GiB.
These are shared-host diagnostic timings with other activity uncontrolled.
No own build or correctness suite overlaps timing.

The 18 historical pairs measure the candidate before the final EILSEQ
and allocating-wrapper scope corrections. All complete with matching verdicts:
ten FAILED and eight
SUCCESSFUL on each build. Aggregate CPU is 1,307.11 s at base and
1,313.24 s at that candidate (ratio 1.0047); maximum paired CPU and RSS
ratios are 1.1025 and 1.0587. No repository regression threshold is crossed.

Final-model correctness suites and the buffered-output watchlist run after
both corrections. All 18 prepared guardrail IR files compare
byte-identical between the measured and final models, removing only the
ModuleID line; both hashes and byte counts are retained for every input.
The historical timings remain measurements of the earlier model stage.

| Guardrail | Base CPU s | Pre-EILSEQ CPU s | RSS ratio |
| ---: | ---: | ---: | ---: |
| 1 | 103.14 | 102.42 | 0.9910 |
| 2 | 93.81 | 94.30 | 1.0127 |
| 3 | 96.31 | 95.84 | 1.0201 |
| 4 | 102.48 | 104.53 | 1.0090 |
| 5 | 111.13 | 109.79 | 0.9990 |
| 6 | 106.31 | 107.63 | 1.0455 |
| 7 | 103.00 | 100.91 | 0.9936 |
| 8 | 102.41 | 104.25 | 1.0206 |
| 9 | 1.40 | 1.34 | 0.9996 |
| 10 | 0.96 | 0.98 | 1.0010 |
| 11 | 114.79 | 112.97 | 0.9343 |
| 12 | 11.84 | 11.68 | 1.0003 |
| 13 | 102.51 | 102.34 | 1.0261 |
| 14 | 9.92 | 9.72 | 1.0123 |
| 15 | 83.27 | 83.68 | 1.0060 |
| 16 | 7.21 | 7.41 | 1.0003 |
| 17 | 79.64 | 78.58 | 1.0000 |
| 18 | 76.98 | 84.87 | 1.0587 |

The final 11-configuration watchlist has nine matched SUCCESSFUL pairs.
Their aggregate CPU is 2.16/2.19 s, maximum CPU ratio 1.2308 and maximum
RSS ratio 1.0134. The largest CPU ratio is a 0.13/0.16 s pair. The remaining
two controls change FAILED to SUCCESSFUL as intended: the general
non-allocating wide-error control and the full-piece-prefix control.
All runs complete; no cutoff or allocation failure is censored. These
small diagnostic timings do not establish a stable speed change.

| Watchlist | ABI | Base CPU s | Final CPU s | RSS ratio |
| --- | ---: | ---: | ---: | ---: |
| lib_sprintf | 64 | 1.07 | 1.06 | 0.9649 |
| lib_sprintf_nondet_s | 64 | 0.15 | 0.15 | 1.0124 |
| lib_sprintf_s_object | 64 | 0.13 | 0.16 | 0.9966 |
| lib_sprintf_s_object | 32 | 0.13 | 0.13 | 0.9991 |
| lib_snprintf_long_double | 64 | 0.15 | 0.15 | 1.0134 |
| lib_snprintf_long_double | 32 | 0.15 | 0.16 | 1.0005 |
| variadic_vsprintf | 64 | 0.13 | 0.12 | 1.0018 |
| snprintf_wide_locale_ascii | 64 | 0.13 | 0.13 | 1.0105 |
| snprintf_wide_locale_ascii | 32 | 0.12 | 0.13 | 0.9878 |
| snprintf_wide_failure | 64 | 0.15 | 0.15 | 1.0024 |
| snprintf_wide_chunk_failure | 64 | 0.14 | 0.15 | 1.0018 |

Follow-up issues: #936, #937, #939.

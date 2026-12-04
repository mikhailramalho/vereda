# Count stores after wide output conversion failures

The measured base is main 51ac772235f7726943a95b81a5788d7b55195367.
Issue #876's printf("%ls%n", w, &n), with w = {0x100, 0} and n = 7,
wrongly fails assert(n == 7) there. The same program passes natively with
GCC -O0 and ASan+UBSan. U+0100 cannot be converted in the initial C locale,
so the later count store is not executed. No SV-Benchmarks fixture is
changed by this library-semantics fix.

The walker previously performed every count store while scanning the
constant format, without recording whether a preceding wide conversion
failed. The change is confined to bodyless printf-family count effects;
it does not include #839's string-read/bounds checker or a full output
count model. Existing unknown counts stay nondeterministic.

## Model and conservative cases

The count-store parser examines the wide conversions before a %n only when
it reaches that %n, so calls without one do no wide-input analysis, and
wide output after the last count store is not examined either. The input snapshot precedes the
ordinary bodyless I/O summary, with earlier count stores mirrored into it
in format order; aliasing writes can therefore create or remove a later
wide conversion's encoding error. Each count store and its pointer checks
use the accumulated conversion-reached predicate. Failed paths retain
the original bytes and do not report pointer failures for skipped stores.

glibc's C-locale conversion skips the Unicode tag characters
U+E0000..U+E007F (its UNICODE_TAG_HANDLER): they write no byte and do not
fail. Natively (glibc 2.42), printf("%ls%n") of {c, 0} gives r=1 n=1 for
c = 0x7f, r=-1 for 0x80, 0x100 and 0xe0080, and r=0 n=0 for 0xe0000,
0xe0041 and 0xe007f; %lc agrees. For %lc, the C-locale success predicate
is an unsigned wchar <= 127 or a tag character, simplified with the current
path facts. For %ls, known characters are examined as glibc 2.42's printf
converts them: in pieces of at most 256 output bytes (or the remaining
precision), each reading at most one character more than it may write, a
tag character writing nothing. So a tag character neither uses up the
precision nor hides a later failure: %.1ls of {tag, 'A', 0x100} succeeds
and %.2ls of it fails, natively too. A piece of tag characters alone makes
glibc's wcsrtombs read the byte before printf's buffer; natively %.1ls of
{tag, tag} aborts on a glibc assertion. That case, and a tag character
after a possible locale change, keep both outcomes. A symbolic character
fails where it can be neither ASCII nor a tag character, and otherwise
retains both possibilities.
Unknown bounds, unknown precision and unexamined suffixes introduce a
fresh per-conversion outcome, never a new UNKNOWN verdict or an assumed
successful scan. Known prefixes are bounded by the object and precision,
and never exceed the existing Memory::MaxBytes byte budget. Precision
zero returns before reading through the wide pointer. This is not complete
string-safety validation; #823 and #835 retain that separate scope.

The existing setlocale model now maintains a volatile ctype flag. Only a
nonnull locale request for LC_CTYPE or LC_ALL permits non-C conversion
outcomes; a query and LC_NUMERIC leave it alone. Even a locale change may
fail or select an incompatible encoding, so non-ASCII conversion can both
succeed and fail afterward. This follows the existing conservative
collation precedent, without claiming full locale fidelity. Volatile
stores keep the flag in model and linked program IR; the private model
state is not passed to ordinary bodyless-call havoc. A bodyless call that
may write memory outside the program and is not a C library function
(LLVM's TargetLibraryInfo does not name it) may change the locale too, as
an unseen init() calling setlocale(LC_ALL, "C.UTF-8") does natively, or
uselocale. The flag is often not linked then, as the program need not call
setlocale, so the walker instead records that it walked such a call, on
any path, and wide conversions after it keep both outcomes.

## Validation

Both LP64 and ILP32 tests cover constant and constrained-symbolic invalid
characters, precision zero/one/negative, skipped NULL count arguments,
valid empty/ASCII controls, aliasing before the wide conversion, conditional
locale changes, locale queries, other locale categories, and both possible
outcomes after a locale change. A symbolic-input failing twin keeps later
stores reachable. A no-count control uses unresolved wide pointers with
literal n, escaped %%n and a wide suffix after the last count store.

Six native controls per data model agree with glibc under ASan+UBSan:
three safe programs pass and three intentionally false assertions fail,
without unexpected sanitizer diagnostics. The 32-bit binaries require
execution outside the sandbox's SIGSYS restriction. The exact issue
reproducer is FAILED on the base. Linked IR retains the locale flag's
volatile store.

The first source version passed 1,686 own configurations with one existing
skip (path_facts_late_branch) in 256.62 wall seconds and 994 imported
selections in 115.18 seconds, at five workers per suite. The imported set
is every seventh configuration plus printf/locale-name matches, not the
whole imported suite. A subsequent review refined symbolic-invalid
character handling. The final Vereda suite passed all 1,688 configurations
with one existing skip in 254.26 wall seconds. The final imported selection
also passed all 994 configurations, including 501 expected skips. The final
focused selection passed 39 configurations.

## Performance setup

Builds and tests run on CPUs 0-9, at most ten combined workers. Performance
pairs begin only after our builds and suites finish, with three workers on
cores 0-2, fixed core per pair, alternating order, a 200-second wall cap and
6,000,000,000-byte address-space cap. Busybox seq retains its 60-second cap.
The host is shared with other teams, so these are regression screens, not
claims of controlled speedup. Both builds use RelWithDebInfo, LLVM 23.1.6,
camada 0.27 and mimalloc 3.7.0.

The 18 guardrail inputs and first 17 YAML data models are the byte-verified
SV-Benchmarks fixtures at f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25.
The first 17 use their
YAML data model, incremental BMC and unreach-call; uthash SFH test9-2 uses
host width, default checks and --unlimited-k-steps. Seven repository
watchlist cases retain their first RUN line; busybox seq uses -m64 and
default checks. Timeout resource values with incomplete child accounting
are excluded from CPU/RSS ratios and totals (#173).

The 18-case performance screen and watchlist measurements have not been
completed. No performance improvement or absence of a regression is claimed;
these measurements remain pending before merging.

Follow-up issues: #902 (buffered output encoding errors), #823 and #835
(string-read validation), #173 (timeout resource accounting).

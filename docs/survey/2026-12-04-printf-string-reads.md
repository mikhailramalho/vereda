# Validate the strings read by formatted output

A constant narrow printf-family format now validates the bytes read by
its %s and %ls conversions. Each guarded read uses the existing null,
freed, expired-local and object-bounds predicates, with the same property
identifiers as an ordinary load. A precision limits how many output bytes
are read; zero precision reads nothing and negative dynamic precision is
omitted. In the C locale, each encodable wide character contributes one
byte. A non-ASCII wide character ends conversion with EILSEQ before later
specifiers, including later %n stores. These conversion effects remain
active when pointer checks are disabled. If an unchecked wide suffix
cannot be scanned, a nondeterministic failure guard conservatively covers
both successful and failed conversion.

The format is simulated against the call's entry memory. Its %n writes
are recorded once, in order, and replayed with the same values after the
opaque I/O side-effect summary. Thus a %n store can create a NUL for a
later %s, while possible output-side writes do not arbitrarily alter the
input before validation. Conditional encoding failures guard those stores.

LLVM can turn printf with a string and newline into puts, and fprintf
with a single string into fputs. Their models read only the first byte.
The loader marks the actual model definitions it links, and the walker
validates the complete string before those calls. A program's own puts
or fputs definition, including raw IR without debug information, retains
its ordinary body.

The finite scan uses a bound from the pointer's candidate objects and
their path-known sizes, or a constant precision. Unknown provenance and
foreign non-null addresses do not acquire a bound from unrelated exposed
objects. A guarded first character can still settle an immediate NUL,
a known invalid read or a C-locale encoding failure. Otherwise an unknown
bound reports UNKNOWN. Symbolic-size intervals above Memory::MaxBytes,
the existing 1 MiB native byte-operation bound, are not enumerated. A
symbolic allocation with an address-space-sized range therefore returns
UNKNOWN promptly instead of entering a native scan over that range.
Very large constant objects or precisions can still expand a long native
scan if no early NUL or error settles it. Rejecting such bounds outright
would lose the useful early results. Issue #835 tracks a bounded partial
scan that reports UNKNOWN only for an unresolved suffix, to be measured
separately.

Successful bounded scanf %s and %[ conversions now choose a matched
length from 1 through the field width, write a nondeterministic prefix
and a terminator at that length, and preserve the remaining suffix.
Without that contract, scanf followed by printf could spuriously fail
the new read check. %c and unlimited conversions retain their distinct
behaviour, with no added terminator guarantee. The remaining unlimited
scanf overflow modelling is covered by #263.

The imported pfscan copies in esbmc-unix and esbmc-parallel-solving now
record UNKNOWN while retaining KNOWNBUG mode. At pfscan-1.0.c:854 the
first string argument to fprintf is argv[0], whose string object is not
modelled. The old marked FAILED result does not remove that gap. Issue
#632 tracks the argv objects. The other string argument at that call is
another command-line argument or the literal <null>.

Wide-format wprintf and fwprintf need their constant i32 format arrays
decoded and their own conversion semantics implemented; #833 tracks that
work. This change handles %ls in ordinary narrow formats.

The Juliet goodG2B fixture for CWE121/CWE193 char_alloca_cpy_01 has an
upstream wrapper defect: ldv_strcpy copies strlen(src) bytes and omits the
terminator. Its eleven-byte destination can retain a nonzero tail after
ten copied characters, so printLine can read outside it. The new failure
is a real permitted execution despite the safe metadata. A native ASan
reduction confirms the overread; #834 records the complete fixture path,
source revisions and reproduction.

## Validation setup

The code is based on ebbd4b6d and was built with LLVM 23.1.6 and camada
0.27 in RelWithDebInfo mode. Builds and tests ran locally on CPUs
25-29,65-69 with at most ten workers. Paired benchmarks used five workers,
one per physical core 25-29, running main and the change sequentially on
the same core and alternating their order by task. Earlier diagnostic
runs on the previous CPU allocation are excluded from these results.

The Vereda suite completed 1,553 configurations with zero failures and
the existing path_facts_late_branch skip. The imported sample selected
every seventh configuration through index 8,000 and passed all 934
configurations, including existing skips. The focused string-output and scanf
runs passed
all 53 configurations. A direct integration test imposes a ten-second
subprocess deadline on symbolic-size narrow and wide strings, so a native
scan over a pointer-sized interval fails rather than becoming a skipped
regression test.

The eighteen performance guardrails use the existing seventeen
ReachSafety fixtures from f3feef51 with their YAML data models and the
unreach-call property, plus uthash_SFH_test9-2 with unlimited k steps. Each
run has a 200-second wall limit and 6 GB address-space limit. These are
regression screens, not measurements of the new scan cost: unreach-call
disables these checks, and this uthash fixture has no string-output calls.

The default-check sample uses valid-memsafety on eight Juliet tasks and
four SoftwareSystems tasks, with a 120-second wall limit and 6 GB address
space. Its sources come from SV-Benchmarks main at
631007d5eeb26a086fecf40a0bb3f4e46289d731. Each source is byte-identical to
svcomp27-freeze at 512ee1818822b96cec1b27341112a9d3b46c8d5a, the competition
tag named in Actions run 46948623690. The Juliet cases are the good/bad
pairs of CWE121/CWE193 char_alloca_cpy_01 and CWE126/CWE170 char_loop_01,
CWE170 char_memcpy_01 and char_declare_loop_01. SoftwareSystems includes
coreutils-v8.31/comm_3args_ok, coreutils-v9.5-units/factors_trivial_functional
and busybox-1.22.0/basename-1 and dirname-1.

## Performance guardrails

All eighteen tasks returned the same verdict on both builds. Total CPU
was 1,750.78 s on main and 1,754.93 s with the change, a 0.24% increase.
No substantial task moved by more than 5%. The only larger percentage is
hardness 100/file-46, 1.57 to 1.72 s, a 0.15-second difference. Peak RSS
ratios range from 0.933 to 1.056. These measurements show no material
regression; they do not establish a speedup.

The table gives CPU seconds. P05 denotes combinations/Problem05_label,
with the indicated token_ring suffix and .cil-1 ending. The other gcd
entries are in combinations; hardness entries have the common
hardness_kloop_ prefix and _1loop_file suffix. The neural entries refer
to log_5_unsafe.c-amalgamation, poly_8_8_8_thresh_3_unsafe.c-amalgamation
and softmax_7_unsafe.c-amalgamation. The hardware task is
hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl.

| Task | Main | Change |
| --- | ---: | ---: |
| P05/40 + token_ring.02 | 106.76 | 107.24 |
| P05/41 + token_ring.01 | 97.16 | 98.35 |
| P05/44 + token_ring.02 | 98.39 | 97.16 |
| P05/47 + token_ring.01 | 107.79 | 107.41 |
| gcd_1+newton_2_5 | 110.94 | 112.51 |
| gcd_1+newton_3_5 | 119.03 | 119.08 |
| gcd_2+newton_3_7 | 117.68 | 119.61 |
| floats-nonlinear/coral-benchmark20 | 117.29 | 116.15 |
| hardness 100/file-46 | 1.57 | 1.72 |
| hardness 50/file-76 | 1.07 | 1.10 |
| hardware lazyMod.brp2.4.prop1 | 129.65 | 133.50 |
| neural log_5 | 127.02 | 123.02 |
| neural poly_8_8_8 | 119.23 | 122.67 |
| neural softmax_7 | 124.76 | 128.18 |
| seq-pthread/cs_fib_longer-1 | 90.48 | 91.05 |
| hardness 100/file-172 | 9.40 | 9.46 |
| nla-digbench-scaling/fermat1-ll_valuebound20 | 160.37 | 153.86 |
| uthash_SFH_test9-2 | 112.19 | 112.86 |

## Default-check sample and imported expectations

All eight Juliet cases take about 0.21 s wall time on both builds; one
changed bad case takes 0.31 s with the check. Three bad-labelled cases
that previously returned SUCCESSFUL now fail the string-read check.
char_declare_loop_01_bad already failed and still does. Three good cases
remain successful. The remaining good case is the missing-NUL benchmark
defect recorded in #834, which now fails as its actual source permits.
No Juliet case becomes UNKNOWN.

SoftwareSystems wall times and verdicts are:

| Task | Main | Change |
| --- | --- | --- |
| basename-1 | 33.94 s, FAILED | 34.04 s, FAILED |
| dirname-1 | 120 s, timeout | 120 s, timeout |
| factors_trivial_functional | 0.31 s, SUCCESSFUL | 0.31 s, SUCCESSFUL |
| comm_3args_ok | 110.92 s, out of memory | 2.71 s, UNKNOWN |

comm_3args_ok prints program_name with %s at line 176431 in usage. Its
argv-backed string object is missing, the existing #632 gap, so the new
check reports an unsupported bound. This is one newly UNKNOWN benchmark
out of twelve sampled, replacing a memory-limit failure rather than a
completed verdict. The other three software cases have no verdict change.
These small samples establish the observed cost and gaps, not coverage
of all Juliet or SoftwareSystems tasks.

An additional affected-import screen covers printf, scanf and puts names.
It promotes cstd/scanf-bug and github_9354_fputs_fail to CORE, since their
previously missed violations are now detected. The fputs property belongs
to main at the call site instead of strlen inside an ESBMC model, and the
importer translates that expectation on future imports.

The same screen finds that cstd/scanf and scanf_malloc_2 ignore scanf's
return before printing an uninitialized buffer. EOF can leave it without
a NUL even with a bounded field width. Their bodies match ESBMC
58be545d64fbcb5cb47dcdfb8493743358f48564. Native Clang23 ASan/UBSan runs on
those sources with EOF confirm stack and heap overreads; pattern stack
initialization makes a permitted nonzero initial state explicit. Issue
#837 records the commands and upstream assumption. Their SUCCESSFUL
expectations remain intact, while KNOWNBUG with recorded FAILED makes
the disagreement explicit and the importer preserves it. No C bodies are
changed. The updated screen plus output-reader integration test completes
141 configurations with zero failures, including existing skips.

Follow-up issues: #263, #632, #833, #834, #835, #837.

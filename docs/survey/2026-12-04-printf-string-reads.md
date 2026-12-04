# Validate string arguments read by formatted output

This change checks %s and %ls in constant narrow printf, fprintf and
dprintf formats, using the ordinary null, freed, expired-local and object
bounds properties. Precision zero reads nothing; a negative dynamic
precision is omitted. Other output functions retain their existing models.
LLVM's builtin substitutions are disabled on these string-format calls so
that replacing printf with puts cannot bypass the checks. Unknown formats
are preserved until promotion can expose a constant format.

Unknown provenance or a symbolic object size no longer throws Unsupported.
When no finite bound is available, the existing plain-read fallback checks
one character. This preserves verification progress, but does not establish
termination of an unresolved suffix. Issue #835 tracks that remaining gap.
The two pfscan KNOWNBUG records retain their previous FAILED verdicts.

For narrow strings, memory suggests possible NUL locations from known
bytes, array stores and the object's last byte. The search visits at most
32 array nodes and proposes at most 32 locations. Suggestions are not
facts: each location is read again from the current state. A proof requires
an in-bounds zero at or after the input pointer in the same object. This
proves termination without walking every byte. Tests cover an overwritten
zero and a choice between different objects, so neither stale stores nor
a different object's terminator can establish safety.

If that proof fails, the finite scan remains. Arbitrary large buffers
without a provable terminator can therefore still be expensive. The
64 KiB successful-fgets regression exercises the cheap proof directly.
These measurements do not establish constant cost for all string contents.

A module that calls setlocale may successfully convert a non-ASCII wide
character, or encounter an encoding error. The conversion result is
nondeterministic, keeping later %s checks reachable. Without setlocale,
the C-locale failure remains. This is a conservative abstraction rather
than a complete locale or multibyte-output model.

The read check simulates preceding %n stores on an entry-memory copy,
sharing their values with the ordinary post-call stores. The existing
actual %n handling is unchanged. Suppressing actual %n writes after an
encoding failure is a separate existing defect, tracked in #876.

## Scope and dependencies

The earlier scanf termination changes, puts/fputs/fputws interception,
fortified-output handling and post-call %n replay are removed. The
vereda-string-output attribute and duplicate Python integration test are
also removed. Direct user-defined output functions keep their bodies.

The imported cstd/scanf and scanf_malloc_2 tests ignore scanf's result.
EOF can leave their buffers uninitialized, so their corrected expectation
is FAILED and they are CORE. The importer preserves this correction.
The C bodies are unchanged; #837 records the upstream expectation issue.

Successful bounded scanf string conversions still need a separate model
fix (#881). Deferring that work means this change can expose false alarms
when a subsequent printf relies on scanf's missing terminator guarantee.
No scanf fix or benchmark benefit from it is included here.

## Validation

Validation uses LLVM 23.1.6, camada 0.27 and RelWithDebInfo builds on the
shared machine, restricted to CPUs 20-39 and 60-79. Timing screens here
are regression diagnostics, not final speed claims from the benchmark box.
The latest review selects 1,694 Vereda configurations and 934 imported
configurations, both with zero failures, including existing skips. Its
42 focused configurations also have zero failures. Six focused runs are
explicit KNOWNBUGs rather than claimed successes.

## Follow-up review

The string prepass runs only with pointer checking enabled. Unreachable
unchecked branches and their three redundant test files are removed.
The symbolic malloc test now expects FAILED in KNOWNBUG mode: a successful
one-character fallback does not prove the uninitialized string terminates.
The same honest expectation is used for the foreign integer-address case.

String reads now include Memory::garbage, matching direct dereferences.
A heap-loaded uninitialized pointer exercises the new invalid-pointer
claim. Object-zero integer addresses remain a separate model limitation;
they are not garbage provenance, so this check alone does not reject them.
Issue #629 tracks exactly that existing dereference-policy gap.

The string checks have distinct null, freed, invalid, expired and bounds
claim keys. They cannot merge with a later %n write's diagnostic at the
same call. A multi-property regression checks two separate NULL claims
for printf("%s%n", NULL, NULL), in both pointer widths.

Constant object bounds and precisions now respect Memory::MaxBytes, as
symbolic-size bounds already did. Above that boundary the checker uses
the incomplete plain-read fallback rather than expanding a huge scan.
Two 64 MB unterminated-buffer configurations, including a constant
precision, complete promptly and remain KNOWNBUGs. This is an expansion
limit, not a proof that the unscanned suffix is safe. Issue #835 tracks
a complete treatment of that suffix.

NUL proofs are attempted only for finite scans: they cannot shorten the
one-character fallback for unresolved bounds. This avoids spending solver
queries on a proof that would not change what that fallback checks.

## Measurements before the latest review

Sources use f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25, the commit behind
svcomp27-freeze selected by Actions run 46948623690. All builds use
LLVM 23.1.6, camada 0.27 and RelWithDebInfo. The CPU allocation is
20-39,60-79 on this shared machine; these are diagnostic screens rather
than speed claims from the dedicated benchmark box.

The completed e7436115 comparison against main cb868870 ran all 4,411
canonical Juliet memsafety tasks per build. Neither build produced UNKNOWN
or timed out. Total CPU was 786.63 versus 795.29 s, an increase of 1.10%.
Twenty-one CWE121 fgets cases grew by more than 25% and exceeded one CPU
second. CWE129_fgets_01_good rose from 0.44 to 1.41 s, and
CWE129_fgets_65_good from 0.46 to 1.34 s; the largest head time in that
group was 2.15 s. The aggregate does not make those costs disappear.

All 76 changed verdicts were safe-labelled CWE690 char_malloc/realloc
variants becoming FALSE_DEREF. Every changed source contains the same
ldv_strcpy definition, memcpy(dest, src, strlen(src)), omitting the zero.
All 76 input files were byte-identical at the competition revision and
upstream 033f2a20c9384f79225e98d060a7b3719d5a66e7. These are the wrapper
problem tracked in #834, not evidence of an incorrect read check.

A 70-task SoftwareSystems screen with default checks retained the same
11 successful, 16 failed and ten UNKNOWN results. One exit-6 error was
unchanged. Main had 32 timeouts; the change had 31 timeouts and one memory
limit stop. BusyBox seq-1 changed from a 60-second timeout at 3.80 GB to
the 6 GB limit after 58.91 CPU seconds. Neither completed verification.
This is a resource exception, so these measurements do not establish
unchanged memory use. They precede the redundant-proof removal above.

The 18 guardrails were flat in aggregate: 1,625.24 versus 1,624.87 CPU
seconds, with unchanged verdicts. They run under unreach-call, except
uthash, and therefore do not measure the new string-check cost. Seven
additional cases used their actual RUN flags. They exposed two exceptions:
26_exStbKey rose from 2.81 to 50.20 CPU seconds, and 27_exStbFb changed
from FAILED at 94.08 CPU seconds to a 200-second timeout. The timed-out
run's incomplete child accounting is not used for a CPU or RSS comparison.
These findings keep the PR on hold until the reviewed source is rechecked.

The machine reboot removed the temporary artifacts after these runs.
The figures describe the completed e7436115 experiment, not the final
reviewed source. The latest source is measured separately against the
same main revision before any new performance claim is made.

## Final review validation

The reviewed source committed as d4e71e19 was built just before that
commit, so its binary version banner still identifies e7436115. It
includes all four later review fixes described above. The direct baseline
is cb868870. No scanf model change is included on either side.

All 18 guardrails completed with unchanged verdicts. Total CPU was
1,635.54 s on main and 1,634.34 s with the review, a 0.07% difference.
No individual guardrail increased by more than 5% CPU or 10% peak RSS.
This is a shared-host regression screen, not a speedup claim.

The table gives CPU seconds. P05 denotes combinations/Problem05_label
with the listed token_ring suffix and .cil-1 ending. The gcd tasks are
also combinations; hardness names expand to hardness_kloop_N_1loop_file-M.
The other shortened names identify the same standard ReachSafety tasks
used by the earlier 18-case screens.

| Task | Main | Review |
| --- | ---: | ---: |
| P05/40 + token_ring.02 | 108.50 | 108.50 |
| P05/41 + token_ring.01 | 98.28 | 99.77 |
| P05/44 + token_ring.02 | 101.15 | 100.28 |
| P05/47 + token_ring.01 | 108.60 | 109.24 |
| gcd_1+newton_2_5 | 113.11 | 114.03 |
| gcd_1+newton_3_5 | 111.78 | 110.86 |
| gcd_2+newton_3_7 | 109.42 | 109.87 |
| floats-nonlinear/coral-benchmark20 | 111.41 | 109.89 |
| hardness 100/file-46 | 1.51 | 1.42 |
| hardness 50/file-76 | 1.06 | 1.08 |
| hardware lazyMod.brp2.4.prop1 | 125.07 | 125.95 |
| neural log_5 | 119.89 | 118.75 |
| neural poly_8_8_8 | 116.44 | 116.46 |
| neural softmax_7 | 118.00 | 117.53 |
| seq-pthread/cs_fib_longer-1 | 89.08 | 89.01 |
| hardness 100/file-172 | 8.34 | 8.26 |
| fermat1-ll_valuebound20 | 89.73 | 90.32 |
| uthash_SFH_test9-2 | 104.17 | 103.12 |

The additional tests use their actual RUN flags and the same 200-second
wall and 6 GB address-space limits. Their CPU times are:

| Task | Main | Review |
| --- | ---: | ---: |
| 32_floppy | 112.87 | 112.59 |
| 27_exStbFb | 90.20 | timeout at 200 s wall |
| 33_s3_srvr_blast_04 | 148.42 | 143.92 |
| 11_cars | 23.39 | 23.97 |
| lib_glob | 19.68 | 18.74 |
| lib_glob_append | 8.70 | 8.75 |
| 26_exStbKey | 2.83 | 20.35 |

All completed watch-list verdicts agree. 26_exStbKey still costs 7.2 times
main's CPU and 3.2 times its peak RSS (151 versus 490 MiB). Its final walk
is 1.17 s, but solving takes 17.96 s. 27_exStbFb still times out during
the bound-8 walk where main completes. The timeout's incomplete child
accounting is excluded from CPU and memory comparisons.

The recovered BusyBox seq-1 source uses the same frozen revision with
-m64 and default checks. Under a 60-second wall / 6 GB address-space cap,
main times out and the review reports out of memory after 55 CPU seconds.
This differs from the earlier physical-memory cgroup screen, so those
cutoff memory figures are not directly compared. Neither run completes.

The four code-review comments and constant-expansion cap are addressed,
but these performance blockers remain. The PR stays on hold. Issue #883
records the cases and next investigation; #881 remains deferred.

Follow-up issues: #263, #629, #632, #833, #834, #835, #837, #876, #881, #883.

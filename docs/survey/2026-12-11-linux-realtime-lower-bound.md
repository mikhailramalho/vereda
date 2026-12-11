# Linux realtime lower bound and who-2

Issue #1514's busybox-1.22.0/who-2 counterexample is spurious on the
modelled Linux platform. Main (4efb5fc4), LP64, incremental BMC, reports an
overflow at line 2999 with `time(NULL) == LONG_MIN`.

The path enters `__main` in who mode, obtains a nonnull utmp record with a
nonempty user name and a matching type or option, constructs the terminal
name, and takes the successful `stat` branch at lines 3098–3100. That calls
`idle_string(str6, st.st_atim.tv_sec)`. The subtraction is **not** of the
32-bit utmp timestamp: that field is used later for `ctime`. The benchmark's
own `stat` body at lines 3044–3051 supplies a nondeterministic long and
explicitly assumes it nonnegative on success. Thus the subtrahend ranges
from zero through LONG_MAX. The printed counterexample does not expose its
concrete value, but the reported LONG_MIN minuend requires it to be positive
for this overflow.

The library model supplied an arbitrary signed long for `time`, admitting
LONG_MIN. Linux's `include/linux/time64.h`, `timespec64_valid`, rejects
negative realtime settings; `timespec64_valid_settod` additionally limits
the upper setting to leave room for uptime. This is a platform restriction,
not a general claim about all ISO C implementations or historical timestamp
arguments. `time` can also return -1 on failure, including overflow on a
32-bit time_t. The corrected model preserves that result and every
nonnegative representable time_t. It deliberately imposes no upper bound
based on today's date, filesystem timestamp ranges, or the host clock.

For a nonnegative stamp s <= LONG_MAX and now >= -1, the exact difference
lies in [-1 - LONG_MAX, LONG_MAX], so the benchmark's subtraction cannot
overflow. No walker, summary, or utmp encoding change is needed.

The adjacent `timespec_get(TIME_UTC)` model had the same impossible negative
realtime seconds. Its successful realtime result is now nonnegative too;
other bases retain their previous treatment. Arbitrary timestamp arguments
to calendar conversions and `difftime` remain signed, including dates before
the epoch.

Two regression pairs subtract LONG_MAX (safe) and LONG_MIN (overflow) from
`time` and successful `timespec_get(TIME_UTC)` results. All four fail with
main's models. Native Clang AddressSanitizer and UndefinedBehaviorSanitizer
runs pass for the safe twins and diagnose signed overflow for the failing
twins. Leak detection is disabled because this execution environment denies
the ptrace operation LeakSanitizer requires; address and undefined behavior
instrumentation remain enabled.

## Other clock entry points

`gettimeofday` and `clock_gettime` previously had no bodies. Their generic
external-call treatment therefore admitted the same impossible seconds.
Both now have models, with actual output stores on success, normalized
fractional fields, and failures that set errno and leave the output as it
was. EFAULT, a copy that faults partway, needs an output the program cannot
write through, which Vereda already reports on the success path's stores,
so partial copies are not modelled. Unlisted clock IDs keep unconstrained
seconds.

The fixed-clock lower-bound checks use these local Linux references:

| Clock | Basis for nonnegative seconds |
| --- | --- |
| REALTIME, REALTIME_COARSE | Realtime setting validation in time64.h; unsigned xtime_sec in timekeeper_internal.h; coarse time uses the same origin. |
| MONOTONIC, MONOTONIC_COARSE | Elapsed time since boot, documented in clock_gettime(2). time_namespaces(7) explicitly rejects offsets making a clock negative. |
| MONOTONIC_RAW | Raw elapsed hardware time; unsigned raw_sec in timekeeper_internal.h, without frequency correction. |
| BOOTTIME | Monotonic elapsed time plus time suspended; namespace offsets have the same nonnegative-time restriction. |
| PROCESS_CPUTIME_ID, THREAD_CPUTIME_ID | Nonsettable consumed CPU time; sched/cputime.h and sched.h use unsigned nanosecond accounting. |
| TAI | Seconds remain unconstrained: headers show the realtime/TAI offset construction but do not establish all offset-update bounds. |

The elapsed-time, CPU-time, and realtime bounds have direct support in the
installed headers and manuals. The installed headers do not contain the
NTP/leap-offset update bodies for TAI. Those administrative edge cases could
not be independently audited against full kernel source with network access
disabled, so no seconds lower bound is applied to TAI. None of
these bounds is inferred from the wall clock on the verification host.

The installed glibc headers document zeroing a nonnull obsolete timezone;
gettimeofday(2) documents ignoring it. Reading the actual glibc binaries
also finds full zeroing in the i386 wrapper and first-byte zeroing in the
x86-64 syscall fallback. The model permits untouched or zeroed bytes,
including partial clearing, rather than treating nonnull tz as an error.
There is no locally installed full glibc source tree; header and binary
inspection are the available evidence.

Two additional failure cases must be retained for soundness: the installed
i386 glibc wrappers explicitly return EOVERFLOW when the 64-bit seconds do
not fit time_t, and clock_gettime(2) documents ENODEV and ENOTSUP for dynamic
clocks. Fixed IDs therefore allow EINVAL/EFAULT, plus EOVERFLOW on ILP32;
other IDs retain arbitrary positive device errors. EOVERFLOW leaves the
timestamp unchanged, while timezone clearing may already have happened.

The new safe/failing subtraction twins run under both LP64 and ILP32, with
additional reach_error checks on successful timestamp ranges, return values,
errno, nanoseconds for all nine fixed IDs, seconds for the eight established
nonnegative clocks, and timezone bytes. Null-output tests retain the
glibc nonnull-argument failure when models are linked. Main fails both safe
subtraction twins spuriously at both widths; the corrected models prove
them and preserve both real overflows. Native LP64 ASan/UBSan agrees.
Native ILP32 executables compile with the installed Clang 21 runtimes but
are killed by the execution sandbox with SIGSYS before testing. Running
those same sanitized executables under qemu-i386 agrees with every expected
result; this is emulation, not native validation.

An exploratory literal address-one pointer test exposed separate fixed-address
memory semantics: Vereda accepts this address while native vDSO execution
faults. It is not a clock-model issue, and is not changed here. The retained
null-output tests have matching native and verifier expectations.

who-2 now completes bound one and reaches the bound-three solver in both
modes. Each run is killed at its separate 300-second limit: UNKNOWN by
timeout, with no false verdict. K-induction reports an external call in
the loop prevents its inductive step. A full benchmark proof remains
unverified within this budget.

The final build and model-attribute check pass. The targeted new-API checks
pass all 17 runs. The final required ctest halves both report `100% tests
passed, 0 tests failed out of 2123`, in 161.44 and 209.13 seconds, with two
and three skips respectively. Native LP64 and emulated ILP32 sanitized
twins agree with their expected outcomes. The stray root witness was removed.

Vereda accepting a write through a pointer made from an integer, as the address-one test showed, is #629.

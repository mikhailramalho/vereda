# Per-CPU byte-store segment placement

Review follow-up for #910 and PR #929, based on commit
`605a1a74dd8b4979132777cb86dc60398085cfde`.

The promoted i32-immediate exception treated a GS prefix anywhere in the
normalized instruction as a per-CPU store. Removing that prefix then made
an invalid segment-qualified immediate source look like the supported
memory-destination form. Require the pre-removal normalized instruction
to be exactly `mov $1,%gs:$0`. This gates only the new fitting-immediate
exception; pre-existing typed-operand normalization is unchanged.

LLVM 23.1.6 rejects native `movb %gs:$1,byte(%rip)` with an invalid-operand
diagnostic. The prior PR binary answers SUCCESSFUL on that source; the
corrected binary answers UNKNOWN. The regression checks the latter rather
than treating a native compiler error as a verifier result.

The focused per-CPU and kernel-atomic selection passes all ten
configurations in 1.37 s, including the supported immediate byte stores,
false assertions, unmodified wide registers, unsized opcodes and the new
segment-placement control. All compilation and testing is local on CPUs
30-39 with at most eight build/test workers. No other task's build or
measurement overlaps these checks.

This targeted review correction adds no performance measurement. The
measurements in the 2026-12-04 per-CPU byte-immediate entry retain their
recorded implementation-stage qualifications. The separate register-byte
modifier extension remains tracked by #926.

Follow-up issues: #926.

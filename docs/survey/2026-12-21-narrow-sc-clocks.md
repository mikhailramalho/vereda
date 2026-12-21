# Narrow SC comparisons and early object admission

SC event clocks retain their 64-bit interface. Their defining equalities zero
extend a rank and slot encoding whose width is computed from the complete
ledger, with widths of 64 or greater rejected. Consequently every event clock
is exactly representable in clockBits, even for disabled events. Read-from
sources now have that width directly; equalities, unsigned source bounds, and
initialization comparisons use extracted event clocks and a zero of the same
width. Rank comparisons already used extracted rank bits. No memory value,
object identity, lifetime clock, or final-state sentinel is truncated.

Atomic-region exclusion checks skip a Local event only when its clock and
guard have already been checked. Coalescing preserves those terms. The
remaining check is identical, including the thread and all foreign regions;
clocks are unique to an instruction in its thread. Different guards retain
separate checks. Event indices and atomic-region membership are unchanged.

Thread memory admission rejects TLS and heap candidates whose object equality
folds to false before constructing their lifetime terms. Such a candidate
previously contributed false to valid and admitted. Symbolic equalities still
receive the complete lifetime, bounds, and release checks.

The regression matrix covers TLS addresses and heap objects passed to pthread
workers, joined accesses, competing writes, and multi-byte stores inside
balanced verifier atomic regions, with 32-bit and 64-bit targets and positive
and negative assertions. Native atomic markers use a mutex when NATIVE_TEST
is defined. Reach checks use the unreach-call property; the supported explicit
race option is --ub-data-race-check. Native sanitizer runs use the host ABI.
LeakSanitizer reports no leak in any of the new 64-bit programs.

The full named measurement sample completed: 685 local RUN configurations
from 461 matching files and 40 external tasks (14 pthread*, 14
goblint-regression, 12 ldv-races). Each binary ran each configuration in verdict
and dump mode, with three workers, a 60-second timeout, and an 8 GB address
limit. The external sample uses YAML property/data-model flags and BenchExec's
incremental BMC and k-induction options. No verdict changed. The 29 definitive
external answers all match their YAML labels; nine tasks time out and two
return errors with both binaries.

For completed nonempty dumps without an unsupported/incomplete diagnostic,
the 608 local pairs total 12,812,381 bytes on main and 12,693,488 on the branch
(0.93% smaller); summed dump wall time is 204.14 versus 205.85 seconds. The 32
external pairs total 9,453,072 versus 9,222,833 bytes (2.44% smaller), and
42.37 versus 39.58 seconds. These subsets exclude incomplete or unsupported
dumps and static proofs that emit no formula. The complete per-run report also
records those excluded outcomes. Normal dump-only runs return UNKNOWN because
they do not solve the property; that alone does not mean a dump is incomplete.

Across definitive verdict pairs, summed frontend-inclusive wall time is
247.66 versus 255.90 seconds for 604 local configurations and 107.57 versus
117.08 seconds for 29 external tasks. Shared-machine timings are guides;
these measurements establish no speedup in verdict mode.

All 20 new verifier configurations pass on both binaries, and all 21 focused
CTest cases pass, including the clock-rank unit test. Native ASan/UBSan exits
agree with all twelve source expectations; TSan detects the four intended
races and reports no races for the four synchronized TLS/heap cases. The
installed compiler lacks i386 sanitizer runtimes, so native sanitizer runs use
the host ABI while verifier checks cover both ABIs.

The two broad CTest shards reached their 295-second cutoffs. A
remaining-case batch passed all 2,193 selected configurations. After correcting
launch overlap and separating native sanitizer children from verifier address
limits, all reruns passed, including the existing SC native aggregate (203.34
seconds). The combined 9,104-case inventory has 8,978 passed, 126 skipped, and
zero remaining failures across the split runs and retries.

Follow-up issues: none

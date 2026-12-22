# Historical heap observations in no-overflow induction

The no-overflow wrapper enables Clang's signed overflow and shift checks.
An operation on a list node from an earlier iteration used to stop the
inductive step before the solver saw the arithmetic. A historical heap
tag can stand for more than one allocation at a site, so it would be
unsound to use a single generation's contents for all those operations.

## What the step may observe

Sequential no-overflow now uses the scalar history rules of unreach-call.
A fresh read can take the value the concrete generation had at each
observation. Two reads need not agree. The same reasoning applies to
the old value of a sequential atomic update. Equality on summary
pointers can choose either answer. Returning a pointer or passing it to
an ordinary function carries the tag to its first use. The exact base
case still checks real executions.

Under these flags the walker counts sanitizer checks. It does not check
pointer bounds, lifetime or leaks. A free of a summarized generation
does not kill every allocation at that site. A remaining LLVM objectsize
intrinsic already means an unknown size, and the modeled object-size
query gets a fresh size on a historical object. Length and comparison
summaries produce fresh values, retaining restrictions from explicit
counts. For a pointer-returning search the overflow check can depend on
the offset of the match. The step therefore admits a match beyond the
summary row's extent when searching a historical buffer. A memchr match
must still respect its explicit byte count. Concurrent walks, sequential
thread prefixes and unsupported observations keep their refusals.

## Allocating prefixes

Simply admitting these instructions made the next step attempt a large
solver query on nondeterministic uthash test1. Even a completed producer
loop had an arbitrary exit state. Making more reads fresh did not help.
A sequential overflow step now unrolls an earlier allocating loop from
its incoming states when unwinding assertions are enabled. This keeps
the distinct concrete allocations and bytes for the consumer. Any open
prefix cut remains a proof obligation. The selected loop itself retains
the history abstraction.

An experimental version allowed an incremental checkpoint inside that
prefix. Restoring its frames after the selected step had switched from
assuming to checking could discard the prefix's remaining iterations.
The new prefix regression builds a list of arbitrary length and uses
its indices as shift counts. Length 33 reaches an invalid shift. That
prototype incorrectly proved safety at three. The walker now rebuilds
an open prefix before entering the selected step at a deeper bound.

## Measurements

Release build at 34e6b7644 with LLVM 23.1.6, two logical CPUs per task,
60 seconds wall time and 6 GiB address space. Both no-overflow lists
from run 50969192448 used the YAML inputs and data models with
`vereda-wrapper.py --incremental-bmc --k-induction`. Times include
the wrapper.

| List | TRUE | Wrong | Timeout | Total wall (s) |
| --- | ---: | ---: | ---: | ---: |
| Previously solved (baseline) | 44 | 0 | 0 | 52.41 |
| Previously solved (patch) | 44 | 0 | 0 | 64.62 |
| Previously unresolved (patch) | 14 | 0 | 55 | 3317.46 |

The 14 proofs took 7.24 seconds combined. The two recursive allocation
cases were rec_malloc_ex2 at depth one (0.31 s) and rec_malloc_ex11 at
depth three (1.71 s). The other 12 were the nondet_test1 pair for each
of BER, FNV, JEN, OAT, SAX and SFH, also solved by #2424.

The initial timing increase concentrated in six JEN and SFH test7 and
test10 runs. Repeating these six in patch, baseline, baseline, patch
order took 76.14 seconds on baseline and 76.35 seconds with the patch
across the two repetitions per binary.

After merging main 8b7577fd0, I rechecked all 58 successful tasks
against that revision. The 44 controls stayed TRUE (21.38 s on main,
20.24 s patched). All 12 test1 proofs stayed TRUE (4.47 s on main,
5.12 s patched). Both rec_malloc cases timed out on merged main and
proved with the patch in 0.31 and 2.12 seconds respectively. The 55
initial timeouts were outside this second comparison.

The safe regression proves at bound one. The false twin overflows when
an earlier node containing INT_MAX is read and incremented. A native
three-iteration harness with GCC, -O1, shift and signed-overflow UBSan
and no recovery exited cleanly on the safe case and diagnosed
2147483647 + 1 on the false twin, at both 32 and 64 bits.

The k-induction subset on merged main with the patch had 1,682
passes, 11 skips and no failures in 138.96 seconds. The regression from
#2424 still requires FALSE_OVERFLOW at both widths. Its earlier expected
refusal for a covered historical observation is now forbidden.

## Checking the prefix before the consumer

The first CI bench on 7120ee25d found only one regression, the new
64-bit prefix-cut control. Both binaries spent 0.07 seconds solving
the base. The step checked the consumer's shift before the prefix cut.
A failed candidate then triggered another shift query on the partial
heap. The prefix already had an open back edge.

When a sequential overflow step has neither abstract nor concrete
inner cuts, test its mandatory loop cuts before its properties.
An open cut leaves this attempt inconclusive. A closed cut still goes
through the full verification path. No base query or safety check is
removed from any successful proof. Inner cuts retain the usual order
because a transition can refine them.

Three interleaved tests/run.py runs per binary at the fixture's own
flags gave median process wall times of 0.49 seconds on 02647e069,
2.40 on 7120ee25d and 0.54 after ordering the cuts first. The first
fixed run took 1.39 seconds. Peak RSS fell from about 123 to 62 MiB.
All runs remained UNKNOWN. All 113 targeted history and overflow
registrations passed, and all 14 historical gains and 44 controls
remained TRUE.

Follow-up issues: none.

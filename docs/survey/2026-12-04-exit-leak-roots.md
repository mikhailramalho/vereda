# Exit leak roots belong to active frames and current variables

Issue #922 reports two false successes at exit: a pointer left in a
returned frame, and an old SSA value of a variable since overwritten.
The base is 25febe36d7aedef77d4ed599212eefa073e4e3b8. The issue's cited
4e398205c1e514efd0b4c4f147552946ca080537 is an ancestor of that base.
Both original C examples answer SUCCESSFUL on the exact base. Native
Clang -O0 -g with AddressSanitizer/LeakSanitizer reports one direct 4-byte
leak in each. This intentionally differs from ESBMC's result in the issue.

## Root semantics

Memory::untracked now receives explicit active stack-object roots in
addition to register roots. Static roots and live heap reachability keep
their existing rules. A stack object's contents count only where an active
invocation owns that object and its allocation and lifetime guards hold.
A global dangling pointer into a returned frame does not revive its old
contents. Main's return still excludes every stack frame; valid-memcleanup
still checks all unfreed allocations independently of reachability.

The walker records stack objects separately from its mortal-object list.
That list is an access-check optimization and omits objects that matter to
leak reachability. By-value argument copies and variadic save areas also
belong to their active invocations. Returned frames cease to supply roots;
lifetime start/end updates the scope guard under the execution guard.
Frame copies already held in incremental checkpoints carry this state, so
no separate rollback journal is introduced.

A source variable's current pointer is updated under its execution guard,
using an ite to retain its value on other paths. Identity includes both
the DILocalVariable and the inline call context, preserving shadowed and
inlined variables. A record after one instruction is processed before the
next, when its defining value is available. Definitions must strictly
dominate the record's attached instruction. A forward/self-definition
record cannot use a stale binding from an earlier invocation or iteration.
LLVM 23.1.6 already rejects reachable self-use in its dominance query; the
explicit inequality is a defensive check. PoisonValue is included by
UndefValue::classof and is rejected by the whole-value helper.

Precision is deliberately per variable. Every record for an eligible
variable must describe a whole scalar pointer with no location expression.
A fragment, kill/poison/undef record, unsupported expression, unavailable
value or non-dominating definition keeps the existing conservative named
roots for that variable. It does not disable precision for other variables.
Actual SSA values still used after a suspended call remain independent
roots. Missing debug information introduces no new UNKNOWN result and is
not used as evidence that a pointer became unreachable.

The rejected alternatives were retaining every historical named SSA value,
using only mortal locals as stack roots, applying unguarded variable or
scope updates, and interpreting debug kill records as definite pointer
loss. Each either hides the reported leaks or risks false alarms. More
complete debug-location/scope support is tracked in #930. The existing
conservative fallback at exit inside active recursion remains; recovering
invocation-specific future-use roots is tracked separately in #931.

## Validation

Review revision: per-frame stack and named-root tracking is now enabled only
when valid-memsafety is selected and the prepared module may call exit or
_Exit. Main's return never uses those roots. The redundant direct-API
exit_roots unit has been removed; the source and IR regressions below remain.
The active-stack fixture's comment describes its actual pointer-check mode.

The focused set has 71 passing CTest configurations, including 35 new
source/IR configurations and one unit test with 13 direct walker API
cases. It covers exit versus return in both data models, repeated and
returned recursive frames, active local/global/dangling roots, conditional
updates, inline identity, independent unsupported-variable fallback,
future-use roots, scope end/restart, by-value copies and variadic areas.
The CLI rejects disabling pointer checks with valid-memsafety, so the unit
test sets that walker option directly and checks leak reachability with the
solver. Thirty-four new configurations were replayed on the exact base:
16 expose false SUCCESSFUL answers and 18 preserve existing controls. The
additional self-record control also passes the final focused run.

The full Vereda label ran 2000 configurations: 1999 passed, one known-bug
skip (path_facts_late_branch), no failures, 101.82 seconds wall. A targeted
imported leak/dangling sample had one pass and 51 skips in 2.25 seconds;
a supplementary pointer/global/allocation sample had 116 passes and 49
skips in 4.87 seconds. Neither imported run failed. Builds and checks used
CPUs 10-19 with at most ten workers, and completed before timing.

## SV-COMP context and fixture revision

The two reported failures are synthetic C programs. The related #856
workflow run 47245510813 used Vereda
ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4 and sv-benchmarks
55691fcec091b80732d047a59aca1a37ac2453c8, verified from report job
145072113554's REVISION environment. Current GitLab upstream HEAD was
033f2a20c9384f79225e98d060a7b3719d5a66e7 when checked.

For the four contextual tasks named in #922, every C, preprocessed input
and YAML blob is identical between those revisions. Each YAML selects its
.i input with ILP32:

| Task | Input blob | YAML blob |
| --- | --- | --- |
| memleaks_test7-1 | 6b2711ee7ccc | 1b269bfbd64b |
| 20020406-1 | 581e03b3a02f | 162b2fd04cb1 |
| 20051113-1 | 7d554b814f6a | 8ded48ae295a |
| test-0158-2 | af268a83d82c | 548b1c1bf206 |

memleaks_test7-1 is under c/ldv-memsafety; the other three are under
c/memsafety. Blob IDs above are abbreviated to twelve hexadecimal digits.

The current inputs answer FALSE_MEMTRACK on both base and head, each in
about 0.17 seconds, with valid-memsafety, ILP32, max-k-step 10 and a
60-second cap. These are main-return cases: their outcome does not claim
to resolve #856's valid-deref label question. No upstream fixture change
accounts for the two synthetic exit bugs, and no current-SV improvement
is claimed from frozen historical inputs.

## Historical performance guardrails

Release builds use GCC 15.2.0, LLVM 23.1.6 and camada 0.27. The exact base
binary was reused only after checking its base commit and content hash.
The historical eighteen inputs retain sv-benchmarks revision
f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25. Cases 1-17 use their YAML data
model, incremental BMC and unreach-call; case 18 retains the historical
host-model unlimited-k-steps invocation. Each process has a 200-second
wall limit and 6 GB address-space limit. Three workers use CPUs 10, 11 and
12, alternating base/head order. Other agents use disjoint cores on this
shared host. Local timing differences are diagnostic, not speedup claims.

All eighteen verdict pairs match and finish below the caps. The table
gives base/head pairs; F means FAILED, S means SUCCESSFUL. RSS is peak MiB.

| ID | Wall B/H s | CPU B/H s | RSS B/H MiB | Verdict |
| --- | --- | --- | --- | --- |
| 01 | 98.39/95.89 | 98.00/95.58 | 782.8/781.4 | F |
| 02 | 88.89/90.39 | 88.59/90.10 | 788.1/795.7 | F |
| 03 | 92.19/89.99 | 91.90/89.76 | 762.1/760.8 | F |
| 04 | 98.19/96.89 | 97.96/96.59 | 816.6/800.1 | F |
| 05 | 105.50/105.50 | 105.21/105.27 | 273.5/312.7 | S |
| 06 | 103.00/102.20 | 102.70/101.87 | 311.9/313.4 | S |
| 07 | 100.00/104.70 | 99.76/104.37 | 234.1/232.5 | F |
| 08 | 108.40/101.40 | 108.08/101.11 | 870.1/888.9 | F |
| 09 | 1.41/1.31 | 1.30/1.25 | 138.4/138.2 | S |
| 10 | 1.01/1.01 | 0.94/0.95 | 129.9/129.3 | S |
| 11 | 113.81/116.72 | 113.43/116.34 | 262.1/259.1 | F |
| 12 | 11.62/11.52 | 11.58/11.39 | 222.8/222.3 | F |
| 13 | 100.50/101.40 | 100.17/101.07 | 685.3/679.4 | F |
| 14 | 9.62/9.52 | 9.49/9.42 | 170.0/161.6 | F |
| 15 | 82.38/83.19 | 82.21/82.97 | 312.7/314.5 | S |
| 16 | 7.02/7.22 | 6.94/7.13 | 133.6/133.5 | S |
| 17 | 77.88/78.08 | 77.65/77.83 | 734.8/736.4 | S |
| 18 | 77.38/83.08 | 77.12/82.87 | 520.6/518.3 | S |

Task mapping:

- 01: combinations/Problem05_label40+token_ring.02.cil-1
- 02: combinations/Problem05_label41+token_ring.01.cil-1
- 03: combinations/Problem05_label44+token_ring.02.cil-1
- 04: combinations/Problem05_label47+token_ring.01.cil-1
- 05: combinations/gcd_1+newton_2_5
- 06: combinations/gcd_1+newton_3_5
- 07: combinations/gcd_2+newton_3_7
- 08: floats-nonlinear/coral-benchmark20
- 09: hardness/hardness_kloop_100_1loop_file-46
- 10: hardness/hardness_kloop_50_1loop_file-76
- 11: hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl
- 12: neural-networks/log_5_unsafe.c-amalgamation
- 13: neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation
- 14: neural-networks/softmax_7_unsafe.c-amalgamation
- 15: seq-pthread/cs_fib_longer-1
- 16: hardness/hardness_kloop_100_1loop_file-172
- 17: nla-digbench-scaling/fermat1-ll_valuebound20
- 18: uthash-2.0.2/uthash_SFH_test9-2

CPU ratios range from 0.936 to 1.075. The largest RSS increase is case 05,
273.5 to 312.7 MiB (14.3 percent, 39.2 MiB). Applying the repository's
tests/bench.py comparison margins to these completed pairs finds no
regression: 1.5 times wall time and at least 2 seconds, or 1.5 times peak
memory and at least 200 MiB, with verdict changes checked separately.
The harness here uses the historical limits and sequential same-core
pairs described above, rather than the bench.py CLI scheduling.

Case 05 has identical prepared IR, all bounded SMT dumps through its
observed bound 3, and bound/check/symbol sequences on base and head. A
same-core reverse-order confirmation on CPU 12 completed with the same
verdict:

| ID | Wall B/H s | CPU B/H s | RSS B/H MiB | Verdict |
| --- | --- | --- | --- | --- |
| 05 | 109.31/107.20 | 108.97/106.91 | 271.0/293.7 | S |

The RSS increase repeated at a smaller magnitude: 8.4 percent, 22.7 MiB.
CPU reversed direction. Both pairs remain below the repository's memory
regression margins. This is recorded rather than attributed to a changed
formula or claimed as zero overhead. The new root updates and caches run
only for ValidMemSafety; other properties still construct/move/copy the
added empty frame containers, which have constant overhead.

The requested reverse uthash pair also ran on its recorded CPU 12:

| ID | Wall B/H s | CPU B/H s | RSS B/H MiB | Verdict |
| --- | --- | --- | --- | --- |
| 18 | 79.78/78.78 | 79.54/78.54 | 513.0/512.8 | S |

Its first CPU ratio was 1.075 and its reverse ratio is 0.987. The increase
did not repeat. No stable CPU regression or speedup is established by
these local measurements. No first-pass or repeat run hit either limit.
Source and binary hashes were unchanged, and no own verifier descendants
remained after the measurements.

Follow-up issues: #930 (debug-location precision), #931 (recursive roots).

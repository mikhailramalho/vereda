# Composed pointwise polynomials and byte-array sharing (#1674)

At the start of this session the available main was `759f529f6`, without
#1675. The written-prefix prerequisite was taken from `e3aacd58a` on
`origin/feat/1439-written-prefixes` and applied over that checkout. The shared
remote-tracking refs advanced during the run: `origin/main` now contains
#1675 at `b4be2ea99`. All eight implementation-file deltas are identical to
the prerequisite used here. The merged version also removes the summarized
test runs with over-specific expectations; this change keeps their coverage
and splits the prefix requirements into a separate test. The supplied
comparison binary identifies `5d1c93fda`. This session fetched neither ref.

## Reproduction

`array-fpi/indp3` uses ILP32, unreach-call, incremental BMC and k-induction.
All four writer claims are generated. Writing E for the entry byte array,
C for the counter at a writer header, j for an element index, and byte(v,b)
for byte b of a 64-bit value, each frame claim is

    A[8*j+b] = if 0 <= j < C then byte(P(j),b) else E[8*j+b]

with the counter bounds checked as part of the claim. The four pointwise
expressions, after composing preceding completed prefixes, are:

| Writer | Expression before normalization | Collected expression modulo 2^64 |
|---|---|---|
| First fill | (j-1)*(j-1) | j*j - 2*j + 1 |
| First update | (j-1)*(j-1) + j | j*j - j + 1 |
| Second update | (j-1)*(j-1) + j + j | j*j + 1 |
| Last update | (j-1)*(j-1) + j + j - 1 | j*j |

The actual frame choices retain preceding counters and entry arrays; the
composed expressions above describe their overlapping written intervals.
The strengthened query is the disjunction of the four entry/preservation
violations, the assertion violation and the induction cut, under their
path guards. The full dumped query is retained with the reproduction logs.

Before this change its product function permits
U(1,1)=0 and U(2,2)=0. At j=2 the last expression is then 3 and the reader's
square is 0. Congruence is satisfied, so the arithmetic identity cannot be
proved by that encoding.

The original first strengthened walk takes 7.011 s and reports 447 MB;
its SMT dump is approximately 18 MiB. Folding aligned byte indices alone,
with products exact, reduces that walk to 0.314 s and 47 MB and the dump to
208 KiB. This exact-product trial still times out at 60 seconds. Normalizing
only the initial product also leaves the composed claim uncollected and
does not prove the task within 60 seconds, with either product encoding.

## Implementation and validation

The term builder expands products and collects powers of one atom with
constant APInt coefficients. Arithmetic stays at the claim's original width;
coefficient operations wrap modulo 2^w. A second distinct atom or a cast
boundary leaves that operation unchanged. Pointwise composition distributes
arithmetic through the existing frame choices and collects each supported
arm independently. Every guard and unsupported value is retained.

A current SSA phi is an atom of this normalization. In particular, if the
reader's next counter is i+1, its square remains (i+1)*(i+1), matching a prefix
instantiated there. Expanding that square around the preceding i would
reintroduce an identity between unrelated product applications. The first
strengthened iteration still checks the real stores against all four claims;
no normalized expression is assumed without entry and preservation checks.
The product abstraction itself is unchanged.

The prefix evaluator uses a fresh symbol of the addressable element-index
width and widens it to the counter width. All substitutions replace that
symbol, including its occurrences inside byte addresses. The existing checked
counter bound prevents address truncation in the claimed prefix. This makes
the counter used in arithmetic identical to the one reconstructed from a
byte address. It adds no assumption about signed overflow.

Two general exact folds share byte-array expressions: logical shifting an
aligned address plus a displacement smaller than the alignment discards the
displacement; extracting low bits of an aligned address plus or minus a
constant reads those bits from the constant. Shifting a modular
power-of-two scale back down retains exactly the low input bits that survived
the scale. The folds hold across address wrap. Adjacent bytes then share the
same element expression and reconstruct a complete word before composition.

Diagnostic dumps now include a readable claims file alongside each full
step SMT query. The strengthened first step prints four written-prefix
violation predicates, one reader predicate and one cut predicate.

The final diagnostic indp3 run proves all five loop steps at bound 1, taking
12.531 seconds and reporting peak memory 112 MB. The first strengthened walk
takes 0.016 seconds at 42 MB; its SMT query is 42.8 KiB. A separate prefix-only
60-second control times out at 60.098 seconds with 932.7 MiB peak RSS.

An exact-product control using the final normalization and counter rules also
times out: 60.014 seconds, 79.4 MiB peak RSS. The adopted version therefore
keeps the existing abstraction rather than switching encodings with time.

The new unsigned composed-square program forces byte storage and checks both
ILP32 and LP64. It changes from UNKNOWN at bound 8 to a proof at bound 1; its
subtract-two twin remains FAILED. The three prerequisite prefix tests retain
their intended results. A separate parity test requires a prefix proof with
base summaries disabled; the summary-enabled test only requires success.
This split fixes an over-specific shared expectation found in the first label
run. Native Clang address/undefined-behavior sanitizer runs agree with all
seven C programs using nondeterministic values 2. Leak checking was disabled
because it needs unavailable ptrace permissions; the requested sanitizers
remain enabled.

The polynomial unit checks modular coefficients, exact small-width equations,
full-width constant substitutions, mixed atoms and current-counter boundaries.
The address unit checks raw-SMT equivalence and sharing, including carries
and wrap. The final label halves pass 2,654 and 2,653 tests, respectively,
with no failures and four skips each, in 214.12 and 188.78 seconds.

## Related shapes

The pointwise polynomial chain appears in indp1 through indp5 and their false
twins. indp1 itself has a failing valid-memsafety property and no unreach-call
entry, so it is excluded from the requested measurements; its allocation is
smaller than the long-long accesses. indp2, indp3 and indp4 are the direct
unreach-call identity targets. indp5 ends with an accumulating sum rather than
a pointwise reader and still needs an accumulator/counter relation.

ifcomp, ifcompf, ifncomp, pcomp, ncomp, sqm and nsqm and their conditional/false
variants read a preceding index and often branch on i==0. These are polynomial
recurrences, but do not match a same-index written-prefix expression. In
particular ifcompf is an expected-false task already answered by the base.
The conditional conda/condg/condm/condn and s*if/s*lif families have same-index
updates, but branch-dependent contents are a separate candidate shape. mods,
sina*, ss* and ssina also feed scalar sums into their array updates.

## Requested Arrays sample

The corpus is sv-benchmarks revision
eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26. The sample includes every array-fpi
YAML with an unreach-call entry (137 tasks), plus the seven earlier gains:
144 total, all ILP32, with 75 expected true and 69 expected false. Each run
uses its YAML input and property, LLVM 23.1.6, and incremental BMC with
k-induction. The supplied main identifies commit 5d1c93fd; the change is built
over 759f529f6 with the prerequisite described above.

Each invocation has a 60-second external KILL deadline including the front
end. Two verifier slots are shared across controllers, all on CPUs 20–29.
CTest is the explicitly allowed concurrency exception. Peak RSS is the largest
per-process ru_maxrss in an invocation; a child subreaper and wait4 retain
statistics from killed verifier children. Compilation can dominate RSS for
short answers. Times are local guides, including initial overlap with builds
and CTest. Common conclusive answers are also rechecked in pairs after those
activities finish. No extra Arrays tasks are sampled.

All 288 primary runs completed or reached the specified deadline. Every
conclusive verdict matches its YAML. The change gains 10 proofs and loses no
answer. The original seven gains are retained; the additional array-fpi gains
are indp2, indp3 and indp4. There are no terminal UNKNOWN results or errors.

| Binary | SUCCESSFUL | FAILED | TIMEOUT | Maximum peak RSS MiB |
|---|---:|---:|---:|---:|
| Supplied main | 0 | 69 | 75 | 6849.8 |
| Change | 10 | 69 | 65 | 2708.9 |

The maximum peaks occur on `array-examples/standard_vector_difference_ground` for main and
`array-fpi/s4lif` for the change. Individual timeout peaks need not represent
identical work at the deadline.

The 69 common conclusive answers took 13.792 seconds on main and 16.370 seconds with the change in the initial sweep. The subsequent paired recheck, after builds and CTest, took 11.756 and 11.404 seconds respectively. All rechecked verdicts agree with the initial runs. These are summed wall times including the front end, not CPU times or statistical estimates.

### Every verdict change

| Task | Main | Change | Main s | Change s | Main MiB | Change MiB |
|---|---|---|---:|---:|---:|---:|
| `array-examples/standard_strcpy_ground-1` | TIMEOUT | SUCCESSFUL | 60.012 | 0.217 | 523.3 | 47.2 |
| `array-examples/standard_vector_difference_ground` | TIMEOUT | SUCCESSFUL | 60.473 | 0.842 | 6849.8 | 53.1 |
| `array-fpi/indp2` | TIMEOUT | SUCCESSFUL | 60.042 | 2.114 | 1518.8 | 82.0 |
| `array-fpi/indp3` | TIMEOUT | SUCCESSFUL | 60.018 | 14.968 | 636.9 | 110.1 |
| `array-fpi/indp4` | TIMEOUT | SUCCESSFUL | 60.044 | 14.826 | 696.2 | 86.2 |
| `array-industry-pattern/array_of_struct_break` | TIMEOUT | SUCCESSFUL | 60.246 | 0.179 | 4653.2 | 47.9 |
| `array-lopstr16/break-2` | TIMEOUT | SUCCESSFUL | 60.219 | 0.216 | 3924.8 | 47.9 |
| `array-lopstr16/sum_multi_array` | TIMEOUT | SUCCESSFUL | 60.389 | 0.438 | 6343.2 | 51.0 |
| `array-tiling/poly1` | TIMEOUT | SUCCESSFUL | 60.016 | 0.231 | 601.2 | 47.2 |
| `array-tiling/poly2` | TIMEOUT | SUCCESSFUL | 60.021 | 1.050 | 783.9 | 51.2 |

### Every peak RSS increase above 20 percent

These 19 tasks time out on both binaries. Some reach a higher bound and
others have the same last bound label. The label does not identify the phase
or progress within that final bound. The matched indp3 first-step comparison
isolates the fixed composed-expression cost; this pair of full runs does not
isolate the cause of every later RSS increase from the prerequisite, resumed
steps and base-state growth. Retained-state profiling at later bounds remains
follow-up work.

| Task | Main MiB | Change MiB | Last bound started, main → change |
|---|---:|---:|---|
| `array-fpi/modp` | 684.6 | 1233.0 | 127 → 255 |
| `array-fpi/ms1` | 1188.4 | 1483.0 | 511 → 511 |
| `array-fpi/ms3` | 655.1 | 1731.1 | 511 → 511 |
| `array-fpi/ms4` | 427.3 | 1274.9 | 255 → 511 |
| `array-fpi/ms5` | 970.2 | 1766.3 | 511 → 511 |
| `array-fpi/nsqm` | 558.8 | 1047.6 | 127 → 255 |
| `array-fpi/nsqm-if` | 564.4 | 735.7 | 127 → 255 |
| `array-fpi/pcomp` | 506.2 | 669.6 | 127 → 127 |
| `array-fpi/res1` | 641.5 | 888.5 | 255 → 255 |
| `array-fpi/res1o` | 662.1 | 1837.6 | 255 → 511 |
| `array-fpi/res2` | 657.6 | 842.7 | 255 → 255 |
| `array-fpi/res2o` | 650.7 | 818.9 | 255 → 255 |
| `array-fpi/s1lif` | 1804.1 | 2381.8 | 511 → 511 |
| `array-fpi/s2lif` | 1405.6 | 2030.5 | 511 → 511 |
| `array-fpi/s3if` | 454.4 | 577.0 | 127 → 127 |
| `array-fpi/s3lif` | 1815.4 | 2443.6 | 511 → 511 |
| `array-fpi/s42if` | 719.0 | 968.4 | 127 → 127 |
| `array-fpi/s4lif` | 1717.9 | 2708.9 | 511 → 511 |
| `array-fpi/s5lif` | 1706.8 | 2298.9 | 511 → 511 |

Follow-up issues: #1439, preceding-index polynomial recurrences and scalar accumulator relations (including indp5); #1363, general exact-product step scheduling; later-bound retained-state peak memory on timed-out tasks.

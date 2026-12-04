# Narrow unsigned operations at memory and summary boundaries

Part of #725. This implements unsigned multiplication, division and
remainder narrowing. Signed division and remainder remain tracked in #725,
which stays open. No additional LLVM passes or solver policies are added.

## LLVM screen

The baseline was ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4. Its loader runs
ordinary instcombine and scalarizer after mem2reg and SROA, then shapes
loops and infers attributes. The separately built models also use ordinary
instcombine. Neither aggressive-instcombine nor bdce was already present.

An offline LLVM 23.1.6 opt screen ran aggressive-instcombine and bdce on ten
final prepared modules, including linked models. Wrap, exact and related
assumption flags and noalias annotations were removed between passes. This
was an opportunity screen, not a safety proof for adding passes: the loader
must strip assumptions again before a new pass, and existing prepared IR
contains executable poison operands in some of these cases.

The sample was 32_floppy, github_10063_heap, 11_cars, lib_expf_false,
lib_sinf_false, two Hardness tasks, two ECA tasks and a generated promotion
tree. Aggressive-instcombine changed no instructions. BDCE removed one
and-i32 mask in floppy and calls to empty functions in Hardness, but neither
pass reduced any counted arithmetic width. Ordinary instcombine had already
made the generated unsigned-character product i16 and its final add i8.
This route was not adopted.

## Term rules and proof

The unsigned implementation is 728b0320, with structural-first width
inference in 8822abb2. The later test additions end at 0547922. Required bits
come from global ranges, zero extensions and constant high concatenations.
Structural high zeros are peeled before general range queries, avoiding
unnecessary parent cache entries. Path-specific Known bounds are never
passed into this globally shared builder.

Multiplication needs the sum of operand widths. Division and remainder need
their maximum. Each rule applies only for a proper reduction, keeps at
least one bit, and extends its result back to the original width. Existing
constant multiplication and constant-divisor fold shapes remain intact.

Unsigned division by zero needs special care: SMT returns all ones at the
original width. Unless the divisor is globally nonzero, a wide zero case
guards the narrowed result. Remainder by zero returns the numerator, whose
extension is already exact. Products whose required widths exceed the
original width retain their wrapping operation.

Raw Bitwuzla operations prove equivalence at widths 1, 2, 8, 32 and 64,
including zero divisors, wrapping products, unequal widths, zero-high memory
concatenations, globally bounded symbols and compound path-only range-cache
queries. Global-bound proofs also cover both host widths. The existing
constant-chain and commutative-sharing tests retain their identities.

All targets were built using RelWithDebInfo, LLVM 23.1.6, camada 0.27 and
mimalloc 3.7.0. The full own suite passed 1,519 configurations, retaining its
existing skip. Six subsequently added summary-table configurations and the
expanded solver proof unit passed separately. The sampled imported suite
passed all 934 configurations in 48.39 seconds under its 300-second limit.

## Demonstrated boundaries

Ten ordinary one-bound watchlist, Hardness, ECA and promotion probes retain
byte-identical final SMT. The benefit appears where the walker knows facts
that the rolled IR does not expose to LLVM.

A callee's volatile word loads recover zero high bytes written by its
caller. In this memory case, a 32-bit product becomes 16-bit, and the two
32-bit division and remainder expressions disappear when their assertions
are settled by the resulting bounds.

Three 4,096-element table cases use a globally bounded summary index. The
product needs 24 bits; division and remainder need 12. Reading the tables
through another valid symbolic index then settles the asserted upper bounds.
The profiled LP64 SMT files shrink from 760, 912 and 912 bytes respectively
to 59 bytes each, with no arithmetic left in the final failure formula.

Both data models were measured in two opposite-order pairs per positive
case. Driver check and symbol counts remain unchanged. Walk times are 0--1 ms
on both binaries, and whole-process wall times remain about 0.21 seconds.
The following solving times are the driver's rounded measurements.

| Case | Checks | Symbols, LP64 / ILP32 | Main solve | Narrow solve |
| --- | ---: | ---: | ---: | ---: |
| Byte memory | 3 | 4 / 4 | 39--41 ms | 3 ms |
| Square table | 1 | 1 / 1 | 9--10 ms | 0.000 s |
| Quotient table | 1 | 1 / 5 | 3--4 ms | 0.000 s |
| Remainder table | 1 | 1 / 5 | 3--4 ms | 0.000 s |

These establish reduced solver work, not a startup-level wall-time speedup.

## Performance guardrails

Final production source 8822abb2 remained frozen during measurements. Pairs
ran both binaries on the same physical core and alternated their order.
At most five paired workers used CPUs 20 through 24, with 200-second wall
and 6 GB address-space limits. No build or suite overlapped final timing.

The 17 archived guardrails used SV-Benchmarks f3feef51, their YAML data
models and unreach-call. The eighteenth was uthash_SFH_test9-2.i with
unlimited k steps and the default host width. All verdicts agreed and all
completed within the limit. Initial total CPU was 1678.87 to 1670.71 seconds
(-0.49%); the largest initial RSS increase was 1.4%.

All wall outliers above 5%, including improvements, received two further
opposite-order pairs on their recorded cores. Hardness 46 became exactly
equal in both repeats. Softmax's initial 7.2% slowdown reversed to 7.1% and
5.3% improvements; its exact default-mode SMT is byte-identical at both
visited bounds. Its repeated RSS changes were +8.0% and +9.0%, after an
initial decrease. Poly's initial 5.2% improvement became 3.5% and 3.1%, and
Fermat's initial 9.3% improvement became 3.8% and 4.0%. These variations do
not establish a general wall-time gain.

The final-source watchlist retained each fixture's own RUN flags. Times
below are seconds; all outcomes agree, including heap's max-bound UNKNOWN.

| Test | Main | Narrow |
| --- | ---: | ---: |
| 32_floppy | 83.792 | 84.296 |
| github_10063_heap | 15.823 | 19.227 |
| 11_cars | 24.933 | 24.732 |
| lib_expf_false | 6.916 | 6.716 |
| lib_sinf_false | 6.517 | 6.416 |

The heap increase was entirely walking. Three confirmations gave
15.723/15.823, 15.622/17.523 and 15.521/15.420 seconds for main/narrow.
Their medians are 15.622/15.823 (+1.3%). One confirmation retains a walk
outlier; a consistent slowdown was not established. RSS remained flat.
An earlier car RSS outlier also did not persist above 10% in repeats.

The additional Hardness and ECA sources were exported from f3feef51 and
byte-identical at 5092e58a0044330c449b05177bb13027081af369. The Hardness
cases are kloop_100_1loop_file-46 and kloop_50_1loop_file-76; the ECA cases
are Problem01_label00 and Problem05_label01 from eca-rers2012. The latter
completed with the same FAILED outcome, 108.711/113.113 seconds. The former
was capped on both binaries in the initial unrestricted pair; a final
max-k-step 11 pair returned UNKNOWN on both, 4.414/4.314 seconds. Capped
process CPU and RSS figures are excluded because the wrapper did not reap
the verifier's resource usage. No benchmark body was modified.

Follow-up issues: #725, for the still-open signed and remaining width work.

## Review: construction shape and measurement host

The unit now checks builder identity against explicit narrow 8-bit products
and 5-bit division/remainder, extended to the original width, including the
original-width divide-by-zero arm and zero-high byte concatenations. These
checks run before solver lowering. Linking the strengthened unit against
main's unchanged library fails at the product-shape assertion; the PR
library passes the shape checks and all existing equivalence proofs.

All timing numbers in this entry come from the shared main machine, not
the benchmark box. The near-flat guardrail total is not a performance-gain
claim. The demonstrated benefit is narrower terms, smaller failure formulas
and reduced solve time in the stated memory/summary cases.

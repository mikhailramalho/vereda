# Simple paths and excluded values

Issue #1787 asks how far simple paths take the constant-assignment ECA
programs and what happens when a state update uses arithmetic.

## Checked exclusions

The finite-cell retry recomputes intervals to select pairs of changing
cells. It was losing the active call options on that second analysis.
For example, treating a declaration of reach_error as a returning opaque
call forgets bounds from the first analysis. Pass the same unreach-call
and multiple-property settings on both attempts.

Use the existing pair selection and constants. Propose x != c for each
literal independently, and x != y once per pair with overlapping ranges.
The latter is x - y in the wrapping interval [1,0), exact at any common
bit width. Skip disjoint pairs because their scalar bounds already
suggest distinct values. This only selects proposals. Entry and step
checks can discard any of them, including the scalar bounds.

A reconstruction of the counter probe alternates between 0 and 3.
A second cycle through 1 and 2 can fail when a counter saturates at 10.
On 1ee3c4ce3 it is UNKNOWN through 2 and proves at 12 in ILP32.
Excluding 1 and 2 together proves it at 1. The step rejects the tempting
claim that the counter never reaches 10. No state is projected away.
In the other example, two counters rotate modulo eight. A reset can
change their distance and parity but leaves them distinct. Main returns
UNKNOWN through 2 in ILP32. Both new proofs hold at 1 on ILP32 and LP64.
Changing the transition into the other cycle or resetting the counters
to equal values gives failures at both widths.

## Local coverage

SV-Benchmarks eb5dbd4c217, c/eca-rers2012, all unreach-call YAML tasks
for Problems 01 through 09. These include 362 TRUE and 178 FALSE tasks.
Release, LLVM 23, ten workers on CPUs 10–19 on a shared local machine,
4 GiB address-space limit per process. The command used the front end
with -m32 --property unreach-call --k-induction --simple-path --max-k-step 2.
The explicit search switch from the earlier survey has been removed.
No witness output was requested. Wall time includes compilation.

The five-second sweep used the prototype before omitting disjoint pairs.
Problems 01 and 02 yielded 98 proofs and 22 timeouts. Retrying those
22 with the final version and 30 seconds gave two proofs and 20 UNKNOWN
at the cap. All 100 proofs agree with the expected verdict. Problems
03 through 09 exhausted the five seconds on every task. Of the 540 logs,
362 reached IR loading and 141 reached the first inductive solve. No FALSE task
was decided. These are censored measurements on a busy host. They do
not establish a speedup or the fraction provable with more resources.

For arithmetic, the same prototype and flags with a 100-second limit
on the first TRUE task per problem (lexical order) proved 10_label00
and 14_label00 at 1. The other eight all reached the first inductive
solve and timed out there, before the optional retry. In particular
11_label01 has a29 updates using signed remainder, division and offsets.
The initial ranges cover a4, a8, a25 and a3 but omit a29. Even after a
retry the bounded-pair family would lack that operand. The rotating
counter regression establishes a use for the relation, while these
measurements give no evidence of a new arithmetic ECA proof.

Follow-up issues: #2021 (separate compilation from the first solver
query on an isolated host), #1723 (relations over unbounded cells),
#1511 (cost of interval widening on arithmetic ECA).

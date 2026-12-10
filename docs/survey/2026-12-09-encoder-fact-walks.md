# Fact walks the encoder redoes per instruction

Recorded 2026-12-09.

Issue #1248 lists five places where the encoder walks a term again for every
instruction: `Encoder::assuming`, `Terms::entails`, `Terms::given`, constant
expressions in `Encoder::value`, and three small ones (`Terms::literals`,
`Terms::make`, `rankLess` in `Terms::linear`). None had a measurement. This
entry has them, and the two changes that came out.

## How it was measured

`perf record --call-graph lbr` on the verifier binary, one core, on scaled
probes run with `--unwind N+1` and on three tests with long walks. The LBR
stack is 16 frames, so the share of a function called from a deep recursion
is a lower bound. Times are the least walk time of five runs, base and
changed binaries taking turns, on a loaded machine: read the ratios, not the
seconds.

The probes: `hashc` (a value built from itself N times under one fact),
`entail` (N early exits, each adding a conjunct to the guard, and a store
through a pointer chosen by a nondet), `given` (K branches on `c < 100 + j`
that each add `c` to M fields of a global struct), `cexpr` (N iterations
reading and writing 20 fields of a global struct of structs).

Share of walk time, callees included:

| | hashc 32,000 | entail 16,000 | given 128 × 80 | cexpr 6,400 | trex01 `--k-induction` | mem_store_chain_reads | github_10063_heap |
|---|---|---|---|---|---|---|---|
| `Terms::assumed` | 76% | 6.5% | 74% | - | 39% | - | 3.6% |
| `Encoder::value` on constants | - | 1.2% | 0.9% | 22% | - | 0.8% | 1.8% |
| `Encoder::gep` | - | - | - | 16% | - | 5.1% | 3.7% |
| `Terms::given` | - | 4.6% | 5.8% | - | - | - | 5.1% |
| `Terms::entails` | - | 1.3% | - | - | - | - | - |
| `Terms::literals`, self | - | 0.8% | - | - | 0.3% | 0.5% | 0.2% |
| `Terms::linear` | - | - | 1.1% | - | - | - | - |

## The assuming memo (adopted, for data only)

`Terms::assuming` made a new memo per call, and `Encoder::assuming` kept
results for whole terms only. For `h = (h ^ x) * c` in a loop, every
instruction walked the 256 nodes under the new `h` again. The encoder now
owns the memo for walks of data, cleared where its result cache is, when the
path's facts change. A walk stores a node only while it has budget left: with
none, the walk below the node may have been cut, and a later walk that could
go further must not get that result. A node an earlier walk folded costs a
later one no budget, so a walk folds at least what it folded before, and
sometimes more: formulas can change shape.

Walks of Boolean values (branch and check conditions, which Boolean facts
fold too) keep a new memo per call. With a shared one, 3 of the suite's 20
slowest tests got another formula: lib_glob_append's grew from 244,372 to
267,129 bytes and its solve time from 11.9-14.1 s to 13.6-17.6 s (three runs
each), lib_scandir's grew by 378 bytes. With the memo shared for data only,
both have the formula they had, lib_getaddrinfo's is another of the same
size (its solve time is the same, 29-34 s both ways), and the probe is as
fast.

`hashc`: walk 0.48 s at 8,000 and 2.0 s at 32,000 before, 0.046 s and 0.21 s
after (linear both ways, about ten times less). Peak memory 94 MB before, 96
after. The new tests `assuming_memo_facts` and `assuming_memo_facts_false`
walk in 0.005 s, against 0.026 s.

It does nothing for trex01: there `assumed`'s time is in the range queries
below `decided` (`Encoder::known` 22% self, `Terms::shapes` 13%,
`Terms::srange` 9%), which #1233 covers. Its profile after the change is
the same as before. Nor does it show on mem_store_chain_reads or
github_10063_heap.

## Constant getelementptr (adopted)

`Encoder::value` encoded `getelementptr (@g, 0, 2, 3)` at every use: the
offset walk over the type, the constant, and the pointer taken apart and put
together again. The encoder now keeps the address of each constant
`getelementptr` with constant indices, next to the value of the pointer
operand it was made from, and gives it again while that value is the same. An
undef operand is a new symbol at each use and so never matches, which keeps
one symbol per use. Casts and binary constant expressions are not kept: they
did not show.

`cexpr` 6,400: walk 1.00 s before, 0.85 s after (1.22 s against 1.06 s with
this change alone, in another run). mem_store_chain_reads (8.9 s
against 8.8 s) and github_10063_heap (4.63 s against 4.56 s) are within the
noise.

## Not adopted

`Terms::given`: a memo of results per condition was built and measured. Of
the first 524,288 walks on github_10063_heap, 251,301 repeat an earlier
(value, condition) pair, and 109,960 of 110,980 on `entail`; on the `given`
probe none of 141,702 does. The memo changed no time (heap 3.34 s against
3.38 s, `entail` 1.03 s against 0.98 s, `given` 0.62 s against 0.61 s): the
walks that repeat are the short ones. The cost on the `given` probe is the
64-node walk down each arm's history, which holds none of the terms the
condition bounds, and which changed no arm in any of the three runs.

`Terms::entails` is 1.3% on the probe made for it and absent elsewhere.
`Terms::literals` copies at most 0.8%, `Terms::linear` is 1.1% at most, and
no profile has the lambda path of `Terms::make`. None was changed.

## The 20 slowest tests of the Vereda suite

All 3,679 tests of the suite pass with both changes (5 skipped: KNOWNBUG).
Walk and solve time in seconds, each binary run once on one core of a loaded
machine. Of the 20 formulas, 18 are the base's byte for byte;
lib_getaddrinfo's has the same size with its terms in another order, and
memtrack_list_linked's also differs between two runs of the base:

| test | walk before | walk after | solve before | solve after | verdict |
|---|---|---|---|---|---|
| difference_symbolic_false | 0.002 | 0.001 | 57.2 | 58.0 | FAILED |
| difference_symbolic_false@run2 | 0.000 | 0.000 | 57.0 | 55.7 | FAILED |
| lib_expf_false | 0.002 | 0.002 | 41.6 | 40.8 | FAILED |
| lib_glob | 0.045 | 0.044 | 12.4 | 12.9 | SUCCESSFUL |
| lib_getaddrinfo | 0.062 | 0.059 | 17.8 | 17.5 | SUCCESSFUL |
| fmod_nondet | 0.002 | 0.002 | 14.5 | 14.5 | SUCCESSFUL |
| fmod_nondet@run2 | 0.002 | 0.002 | 11.6 | 11.6 | SUCCESSFUL |
| lib_scandir | 0.031 | 0.031 | 12.0 | 12.5 | SUCCESSFUL |
| lib_glob_append | 0.042 | 0.041 | 8.0 | 8.2 | SUCCESSFUL |
| kinduction_inner_transition_callee_false@run2 | 0.413 | 0.417 | 1.1 | 1.1 | FAILED |
| intrinsic_ctpop | 0.004 | 0.004 | 7.6 | 8.0 | SUCCESSFUL |
| kinduction_inner_transition_callee_false | 0.472 | 0.466 | 1.3 | 1.2 | FAILED |
| return_address_data_safe | 0.002 | 0.002 | 10.3 | 10.2 | SUCCESSFUL |
| lib_lrint | 0.002 | 0.002 | 11.8 | 10.6 | SUCCESSFUL |
| memtrack_list_linked | 0.070 | 0.066 | 12.2 | 12.6 | SUCCESSFUL |
| mem_store_chain_reads | 9.530 | 9.554 | 0.0 | 0.0 | SUCCESSFUL |
| lib_getaddrinfo_false | 0.033 | 0.032 | 7.1 | 7.1 | FAILED |
| mem_lambda_conditional_stores | 2.465 | 2.429 | 2.9 | 2.9 | FAILED |
| lib_tanhf_false | 0.002 | 0.002 | 13.3 | 13.7 | FAILED |
| mem_store_two_objects | 7.636 | 7.982 | 0.0 | 0.0 | SUCCESSFUL |
| total | 20.82 | 21.14 | 299.7 | 298.9 | |

Follow-up issues: `Terms::given` could skip its walk when the value holds
none of the terms the condition bounds (a 64-node walk per arm, most of the
walk on the `given` probe, never changing the arm). Under
`--no-incremental-bmc` without `--unwind`, the `entail` probe goes from
0.09 s at 1,000 iterations to 10.5 s at 1,200 and 37.8 s at 2,000, all of it
in the solver during the walk, once the loop is past `MaxBoundedUnroll`
(1,024).

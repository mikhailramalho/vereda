# Persistent global states for interval candidates

Issue #1317 followed up on #1246 (`docs/survey/2026-12-09-kinduction-analysis-costs.md`):
even after keeping block entry states only at loop headers and moving end states
into place, `intervalCandidates` still grew four times per doubling on programs
with `n` integer globals written under `n` branches and read in a second
function. Each block's end state stored a full `DenseMap` over every tracked
global, so copying, joining, widening, narrowing, pruning and comparing states
across `O(n)` blocks was `O(n^2)` in both time and memory.

## Design

In `src/analysis/intervals.cpp`, `Env` is split into two parts:

- `globals`: a `vereda::util::PersistentArray<ConstantRange>` (`src/util/persistent_array.h`)
  indexed by `Program::globals` (`0 .. n - 1`). It is a balanced binary tree
  with non-atomic intrusive reference counts (as in `memory::Trie`). Copying a
  state copies one pointer; `set()` updates in place while nodes are unshared
  (`refs == 1`), copies only the `O(log n)` path from the first shared node, and
  allocates nothing when the range is unchanged. Equality, `allOf()` (used for
  function input coverage), and idempotent pointwise `combine()` (used for edge
  joins, header widening/narrowing, function input widening, and recursive
  return widening) skip identical subtrees in `O(1)` and preserve pointer
  identity when a combined subtree equals either input.
- `locals`: a `DenseMap<const Value *, ConstantRange>` for narrowed local SSA
  values, function arguments, and (in return summaries) the function's integer
  return value. `prune()` now touches only `locals`, doing no work on globals.

Because `Program` indexes tracked globals in a `DenseMap<const GlobalVariable *, uint32_t>`
and precomputes `fullGlobals`, linear `is_contained(globals, g)` scans are gone,
passing globals into and out of callee summaries is an `O(1)` copy, and an
unknown memory-writing call clobbers all globals in `O(1)`.

A balanced tree over `[0, n)` was chosen over a general Patricia trie because
every reachable state in `Intervals` and `Program` carries the exact same dense
set of tracked globals `0 .. n - 1`. Every tree has identical static shape, so
`combine()`, `allOf()` and `operator==` need no prefix or bit-position logic and
always align corresponding subtrees.

## Measurements

Measured on the probe from `docs/survey/2026-12-09-kinduction-analysis-costs.md`
(`n` integer globals conditionally assigned under `n` branches in `main`,
followed by a loop and a second function reading all `n` globals), running
`build/vereda --k-induction --max-k-step 1` on precompiled bitcode (time from
process start to the first `Checking bound` line, and peak RSS):

| n | before | after |
|---:|---:|---:|
| 500 | 0.540 s, 98.9 MB | 0.047 s, 48.9 MB |
| 1000 | 2.279 s, 297.0 MB | 0.084 s, 60.9 MB |
| 2000 | 9.534 s, 809.1 MB | 0.152 s, 80.9 MB |
| 4000 | — | 0.302 s, 119.7 MB |

At `n = 2000`, time to the first bound drops by 63x (9.53 s to 0.15 s) and peak
RSS drops by 10x (809 MB to 81 MB). Doubling `n` from 500 to 1000 to 2000 to
4000 now scales linearly (roughly 2x per doubling instead of 4x).

## Equivalence and tests

Every operation on `globals` is pointwise identical to the previous `DenseMap`
representation, and all three combine operations (`unionWith`, `widen`,
`intersectWith`) as well as `contains` are idempotent/reflexive, so skipping
identical subtrees cannot change any range.

- On the `n = 500, 1000, 2000` probes, all 501 / 1001 / 2001 `Loop invariant candidate`
  lines match the baseline byte-for-byte.
- On all 32 `tests/vereda/*interval*.c` tests, every candidate line and verdict
  matches the baseline byte-for-byte.
- `tests/persistent_intervals.cpp` (`vereda/persistent_intervals`) checks
  `PersistentArray` against `std::vector`, verifies `O(1)` subtree skipping in
  `combine`/`allOf`, and runs `intervalCandidates` on a 1,000-global branching
  module checking every generated candidate range.

## Review correction: non-returning runs

`returns()` formerly left `globals` at size zero when no return block was
reached. A previous run could already have set the monotone `state.returns`
flag, so a caller could consume that empty tree as a returning summary. Reads,
writes and joins then violated the fixed-size tree invariant. In the old sparse
map, absent globals read as full ranges instead.

The fallback return environment now shares `program.fullGlobals`. The first
reached return still replaces that tree, and only subsequent reached returns
are unioned into it. Full is the fallback for zero reached returns, not the
neutral element of a reached-return union: unioning full into the first return
would erase precision. Non-recursive replacement therefore retains the old
missing-entry-as-full behavior, including the absent integer result. Recursive
runs retain an earlier returning summary when the current run cannot return;
without an earlier return they keep the full-sized fallback rather than the
uninitialized cached environment. Recursive widening only combines actual
returning summaries. `PersistentArray` now asserts matching counts in `combine`
and an in-bounds index in `get` and `set`.

The unit test now really writes a global in its loop (the previous comment
claimed a write that was absent), checks unknown-call clobbering and recovery
by a later store, and checks recursive calls. A controlled cached input forces
a returning analysis followed by a non-returning analysis, covering ordinary
replacement, recursive retention, both combine operand orders, subsequent
get/set, a fresh non-returning recursive summary, and recursive widening with
different global trees. The test includes the analysis implementation to reach
these private states without adding a production testing API.

Normal function inputs accumulate by union and widening. Merely calling a
function with a returning input and then a disjoint non-returning input does
not force the second analysis to stop returning. No C reproducer for this
transition was found; the unit regression deliberately controls the cached
input and does not establish that the transition occurs from C. This is not a
proof that all abstract transfer and narrowing combinations make it impossible.
No C regression with an unexercised claim was added.

Review validation:

- `vereda/persistent_intervals` passes. Compiling the same expanded unit
  checks with the original `intervals.cpp` reproduces the zero-sized second
  non-recursive summary and the zero-sized fresh recursive no-return summary
  as assertion failures. The loop, unknown-call and recursive-call candidate
  checks pass with both implementations. Invalid get/set and both
  unequal-count combine operand orders now assert; before, invalid get/set
  silently succeeded, full/empty combine crashed, and empty/full combine
  returned an empty array.
- The candidates match main's byte for byte: the PR's probe, regenerated, at
  n = 500 and 1000 (501 and 1001 candidate lines, SUCCESSFUL with
  `--k-induction --max-k-step 1`), and all 32 `tests/vereda/*interval*.c`
  under every RUN line (62 runs, 98 candidate lines, identical verdicts).
- The full suite passes. The C probes also run natively under ASan and UBSan
  without a diagnostic.

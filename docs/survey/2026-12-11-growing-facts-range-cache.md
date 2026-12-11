# Growing-facts range cache experiment (#1342)

The prototype did not produce a measurable gain. In the final, quieter run
it made #1233's probe about 35% slower, and all three selected slow-walk
regressions also walked more slowly. Following the issue's stopping rule,
the implementation and its unit test were removed. The encoder is unchanged.

## Existing cache and fact lifetime

At baseline 4efb5fc4bc727758a0f6e8c73dcf082d9fa4fcba,
Encoder::assuming compares assumedFacts.same(facts) before reusing its
folded-term memo. #1258 also keeps Terms' unsigned scratch and signed
sscratch when that snapshot matches and scratchClears has not changed.
Encoder::learn records equalities, narrowed bounds and Boolean/float
truths. Its Terms::narrow queries clear range scratch while inferring bounds.

The walker copies facts into arrivals, learns edge conditions into those
copies, temporarily switches facts for phi values and returning paths, and
restores saved facts at checkpoints and calls. Its common() combines facts
at joins. A single arrival can carry the same path forward; multiple arrivals
cannot be treated as a monotone extension, even when the resulting trie
happens to match one input.

## Soundness and precision

Let F be the old facts and G contain every fact in F plus newly learned
facts. Every execution satisfying G satisfies F. Thus the values possible
under G are a subset of those possible under F. Any sound range computed
under F remains an over-approximation under G. Keeping it cannot by itself
justify a false proof or a false counterexample. This implication does not
hold after a join, a restore to fewer facts, or a switch to a sibling path.

However, retaining a range unchanged can lose folds compared with a fresh
walk: a new bound on an operand may narrow all expressions using it.
Affected expressions need refinement. A finished design must also preserve
the retained range as a refinement seed: intersect it with the recomputed
range, rather than discard useful old bounds if the new walk reaches its
budget. Unsigned stride information and signed bounds both matter.

## Prototype tested, then removed

Facts copies carried a shared generation and a revision. Learning at its
tip extended that generation; learning from an older copy forked it.
Direct edits and multi-arrival common() joins reset it. Reuse still checked
the scratch-clear counter, so other range queries could not lend unrelated
scratch to the encoder.

The prototype detached range scratch during learn's own inference, then
restored unaffected entries. An ordered index of term birth positions
invalidated entries at or after the oldest changed fact. Expressions only
use older operands, so entries before that position cannot depend on a
changed operand. Equality lookups are an exception: an older term can point
to a younger representative. Their source keys were tracked and included
in invalidation. Possibly affected entries were recomputed; the broader
refinement-seed design above was not developed after the performance gate
failed. This was an experiment, not a completed replacement satisfying that
full precision requirement.

A C++ unit exercised unsigned and signed entry survival after a learn,
refinement after tightening an older operand, sibling generation forks,
join invalidation, and equality aliases. Selected results matched explicit
fresh Terms::assuming walks. It passed in the prototype. No C regression
test was added.

## Measurements

All commands inherited CPUs 60–79, as requested for this task. Builds used
the specified LLVM 23, Rust compiler and dependency cache. REGRESS_STATS
identified the three largest walk times in the completed baseline Vereda
suite: mem_store_chain_reads (19.084 s), mem_store_two_objects (11.645 s),
and incremental_resume_nested_deep@run3 (9.943 s).

An initial comparison overlapped regression runs and had substantial load
variation. For example chain reads appeared to improve from 19.564 to
10.442 s, while the complete suite recorded 19.084 to 19.614 s. That apparent
gain did not reproduce. After the suites finished, each selected test ran
with the prototype first and baseline second, both pinned to CPU 60.

| Input | Baseline walk (s) | Prototype walk (s) | Both verdicts |
|---|---:|---:|---|
| mem_store_chain_reads | 10.682 | 11.933 | SUCCESSFUL |
| mem_store_two_objects | 7.810 | 8.529 | SUCCESSFUL |
| incremental_resume_nested_deep@run3 | 3.065 | 3.215 | SUCCESSFUL |
| #1233 probe, N=2000, first pair | 2.479 | 3.346 | SUCCESSFUL |
| #1233 probe, N=2000, reversed pair | 2.532 | 3.398 | SUCCESSFUL |
| esbmc-unix2/27_exStbFb, initial comparison | 3.362 | 3.771 | FAILED |

The probe came from 2026-12-09-range-walk-node-budget.md: an unsigned sum
of nondeterministic inputs returning when s == 12345u, with N=2000 and
--unwind 100000 --no-unwinding-assertions --no-summarize-array-loops.
Its final run order was baseline, prototype, prototype, baseline. All four
runs had zero checks, 2000 symbols, and about 45–46 MB peak memory.
The older survey's 32_floppy baseline timed out at 280 s, so it yielded no
verdict-matched before/after comparison. trex01-2.i from that survey is not
present in this checkout; the selected tests above came from current stats.

## Validation and decision

Baseline ctest halves passed 2081 and 2080 tests; prototype halves passed
2081 and 2081 tests, including the new unit. Both had the same five skips.
All 4083 recorded REGRESS_STATS verdicts matched.

Local timings are only a guide, but the repeated probe and quieter slow-walk
comparisons give no reason to keep this implementation. No optimization
code remains, and no further mechanism was added after this result. The
probe's returning sibling traversal and subsequent facts restoration also
mean that not every learn can safely count as continuation of the last
cached path. A future attempt must distinguish ancestor-valid entries from
entries narrowed on a temporary sibling, while paying less bookkeeping cost.

Follow-up issues: none; #1342 stays open for an approach that tells entries valid on the path's ancestors from those narrowed on a temporary sibling, at less bookkeeping cost.

# Reusing an unchanged inconclusive step (#1330)

Measured on main at `0e33e20a1`, after #1567. The baseline
build has the reuse check instrumented to print a match and continue solving;
its verdict and round logic are main's. This measures the query that would
actually be omitted, including its solving time, rather than counting equal
printed candidate descriptions. No task sweep was run.

## What remains of the original cost

The gen4 probe of the settled-step survey has two loops: main's loop first,
then a loop in a called function. Both have F counters initialized to zero
and incremented together, with non-stopping assertions proposing wrong
`[0,4)` ranges. The callee checks the conjunction that all counters equal
four after its loop. Use unsigned counters to avoid signed-overflow checks.
Here is the reconstruction, so the measurement can be repeated without the
original scratch generator:

```python
F = 32
print("extern unsigned __VERIFIER_nondet_uint(void);")
print("extern void abort(void); void reach_error(void) { abort(); }")
print("void __VERIFIER_assert(int c) { (void)c; }")
def loop(prefix):
    print("unsigned " + ", ".join(f"{prefix}{i}=0" for i in range(F)) + ";")
    print("while (__VERIFIER_nondet_uint()) {")
    for i in range(F):
        print(f"__VERIFIER_assert({prefix}{i}<3); ++{prefix}{i};")
    print("}")
print("static void count(void) {")
loop("y")
print("if (" + " && ".join(f"y{i}==4" for i in range(F)) + ") reach_error(); }")
print("int main(void) {")
loop("x")
print("count(); }")
```

Run the generated C through `vereda.py` with LLVM 23 clang,
`--k-induction --max-k-step 2 --property-file tests/vereda/properties/unreach-call.prp`.
Every run returns UNKNOWN at bound two, proposes 134 candidates (including
additional recurrence proposals), and drops the same 64 wrong ranges.

| F = 32, three runs | before | after |
|---|---|---|
| Step solves per run | 9 | 8 |
| Matching restarted queries per run | 1 | 1 reused |
| Time in that repeated solve | 0.001 s each | omitted |
| Sum of step solve times | 0.012, 0.011, 0.012 s | 0.007, 0.007, 0.007 s |
| Total verifier time | 0.065, 0.229, 0.074 s | 0.038, 0.039, 0.038 s |

The 5.4 seconds reported before the intervening candidate changes is gone.
The remaining repeated query is about a millisecond here. Counts are firm;
these small, noisy timings are guides, not a speedup claim. Times use the
verifier's own timers, excluding Python and clang startup. The baseline
marker precedes the repeated query; its next step-solving timer supplies the
attributed cost. Timers print milliseconds, so zero means below that display
precision.

Targeted imported tests use `--k-induction --max-k-step 8` (and the original
`--std=gnu89` for sum06). These are selected tests, not a suite sweep:

| Test in esbmc-k-induction | Rounds / bounds | Solves before → after | Exact repeats / time before | Verdict before and after |
|---|---|---|---|---|
| sum02 | 8 / 1 through 8 | 8 → 8 | 0 / 0 s | UNKNOWN |
| kinductor_01 | 3 / 1, 2, 3 | 3 → 3 | 0 / 0 s | SUCCESSFUL |
| eureka_05 | 4 / 1, 2, 4, 8 | 13 → 13 | 0 / 0 s | SUCCESSFUL |
| sum06 | 1 / 1 | 1 → 1 | 0 / 0 s | SUCCESSFUL |
| count_down_02 | 1 / 1 | 1 → 1 | 0 / 0 s | SUCCESSFUL |

The nested eureka_05 step makes six inner-transition/refinement retries and
drops one candidate in both builds. Its repeated-looking solves have changed
abstraction inputs; none qualifies. kinductor_01 is run directly despite its
imported FUTURE marker. Its observed proof is at bound three.

## Why reuse is valid

The cache belongs to the retained BMCState, not a loop number or call order.
Destroying that solver destroys the cache. It stores the inputs immediately
before the last query only when the invocation ultimately returns
inconclusive with `abstractInner`, `candidateInner`, and the suspended set
all empty. The next invocation starts with exactly those empty local sets.
Thus no `restore()` can change the list between the recorded query and reuse.
An invocation involving inner transitions or suspended candidates is never
cached, even if its printed final list looks identical.

Before reuse the driver compares the bound, the ordered ordinary and inner
candidate lists, and all four producer/rejection header lists. Candidate
comparison includes stable id, header, SSA value identities and APInt
coefficients, allowed ranges, modulus, and the optional signed condition.
Equal descriptions, equal list length, or equal call order are insufficient.
It also compares the division and floating-point abstraction flags. The
solver, Terms, program, target header, and global options are the same live
objects; the product-abstraction policy is unchanged on that object too.
A different bound or any changed input takes the normal walk and solve path.

The formula already exists on this solver. Replaying a checkpoint at the
same bound repeats its frontier and suffix obligations, possibly with fresh
symbol names; it cannot admit another iteration. The unchanged candidate
inputs install the same claims. A completed walk rebuilt from entry also
encodes the same program, bound and candidate inputs.
Entry evidence and recorded evaluated headers are outputs of the walk, not
formula inputs. Check positions are derived from the exact list; existing
sharing code remaps them when it preserves a solver. A reset cannot preserve
this cache. Learned clauses from a previous query do not change its models,
and exact division/FP equations remain scoped by the existing push/pop.

The cached result is only inconclusive. It cannot prove a property, retire a
loop, or become a reachable counterexample. Producer history is recorded
before solving: if later failed-refinement handling changes it, the next
comparison misses and the producer logic executes again. No equivalence
between different candidate lists or abstraction states is assumed.

## Regression and validation

`kinduction_repeated_step_false.c`, in both pointer widths, drops the range
of a, then must solve with that changed list to refute the range of b, which
held under the old hypothesis. It reuses only the final unchanged query and
finds the reachable error at bound five. Before: seven solves, two drops,
FAILED. After: six solves, two drops, one reuse, FAILED. The new reuse-output
expectation fails on the measurement baseline, as intended.

A native LLVM 23 clang build with ASan and UBSan, supplied with five true
nondeterministic loop choices followed by false, aborts at reach_error with
exit 134 and no sanitizer diagnostic. This agrees with FAILED. The existing
independent-drop regression also exercises hypothesis removal.

The requested Vereda suite partitions both pass their existing expectations
and recorded verdict checks:

- `ctest -L vereda -j10 -I 1,,2`: 100% tests passed, 0 tests failed out of
  2446; real time 182.79 s; five skipped entries.
- `ctest -L vereda -j10 -I 2,,2`: 100% tests passed, 0 tests failed out of
  2446; real time 193.13 s; five skipped entries.

The ten skipped entries are existing known/future cases; their verdicts are
not established by this run. Both RUN lines of the new regression pass.
The build and final whitespace check also pass.

## Decision

Not adopted. On current main the repeated query costs about a millisecond,
not the 5.4 s the issue measured: the cost went with the candidate changes
before it (#1567 refutes independent candidates on one solver). Skipping it
needs a step-input record compared on every entry (candidate ids and terms,
inner bounds, header sets, depth, abstraction flags) and holds only when no
inner loop was abstracted and no candidate suspended. That state is not worth
a millisecond. The prototype and its regression test are not kept.

Follow-up issues: none; reopen #1330 if a probe shows the repeated query
costing again.

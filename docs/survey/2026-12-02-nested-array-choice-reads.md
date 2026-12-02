# Recover words through nested array choices (#723)

Recorded 2026-12-02. Baseline main is 7edd2e2a, including #669 and #668.

## Cause and exact rewrite

The regression starts when #669 turns the first read of a joined global
into a value choice. A later unrelated global write adds another array
choice. Reading the original global must pass through that outer choice
and then the inner one. The existing constant-index reader resolves both
sides but returns a value only when those values are identical. Its
fallback leaves four byte-array selects instead of the earlier word term.

In hardness_kloop_25_1loop_file-163, that prevents the assignment guard and
the property guard from becoming the same term. A redundant conditional
equality remains, bringing three 32-bit unsigned divisions into the solver.
This is not a commutative operand-order mismatch.

The initial candidate allowed the existing read traversal to return
ite(guard, left, right) whenever both branch reads resolved, even when
the values differed. Existing concat
rules join matching byte choices into the original word choice, so no new
concatenation or comparison rewrite is needed. The guard and arm references
are copied before recursive reads can allocate terms.

The traversal retains its shared 256-step store/choice budget, including
both branches. It runs only for constant indices. Symbolic stores that may
alias, unresolved array tails and budget exhaustion keep the exact select
fallback. There is no unrestricted select distribution, solver query,
new memo table or change to the symbolic-index rules from #669/#668.

The current candidate narrows this rule: differing values may be rebuilt
inside a nested read, but the outermost choice must still resolve to the
same value on both sides. This recovers a common word through unrelated
outer writes without retaining every newly exposed top-level value
choice. The narrow candidate passes the structural unit tests and the
reported #723 task, with SUCCESSFUL and millisecond solving. Its full
suite and performance revalidation are pending; the completed suites and
measurements below describe the initial broader candidate.

## Reproduction and tests

A structural nested-choice unit test fails on the parent and passes with
the fix. Independent raw solver selects prove the resolved reads equivalent.
The unit cases cover different backing arrays and arbitrary values,
32-/64-bit words reconstructed from bytes, unrelated outer stores,
symbolic alias barriers, and a shared-subtree DAG that exhausts the common
budget and retains a cached unresolved read. Existing store-budget and
symbolic-index cases remain unchanged.

The SV-Benchmarks reproducer and its inverted assertion are source tests
on both ILP32 and LP64. The original fixture copyright and license remain.
All 1,372 registered Vereda tests finish without failures (one existing
KNOWNBUG skip). All 6,537 imported tests finish without failures (3,054
executed and 3,483 skipped), using 40 workers on CPUs 20–39 and 60–79.
An initial unit run timed out because the stress test asked the solver to
prove a deliberately unresolved 32-level shared array DAG. The final test
checks the traversal limit and cached fallback structurally; smaller
resolved examples carry the solver-equivalence checks.

## Measurements

RelWithDebInfo, LLVM 23.1.6, camada 0.26 and mimalloc 3.7.0. Fixtures are
sv-benchmarks f3feef51. Complete runs use ILP32, incremental BMC and the
unreach-call property, on CPUs 20–39 and 60–79. Baseline then candidate
are run sequentially for each of three repetitions. These are local
comparisons, not absolute predictions for CI runners.

For hardness_kloop_25_1loop_file-163, median complete CPU changes from
145.929 to 0.144 seconds and wall from 146.293 to 0.145 seconds. Both
binaries return SUCCESSFUL in every run. Baseline bound 1 and bound 3 each
spend about 73 seconds solving; the candidate takes milliseconds.
The bound-1 SMT dump shrinks from 36 to 17 definitions, three to zero
bvudiv operations and four to zero selects.

A consecutive 26-task formula sample (family suffixes 150 through 175)
changes two formulas: #163 above and #167, whose remaining division and
four selects disappear (27 to 25 definitions). The other 24 are identical.
This is a formula comparison, not a timing claim about the full family.

The eight-case regression benchmark reports no regressions by its
thresholds. A single side-by-side 32_floppy measurement is slower
(73.06 to 82.59 wall seconds); a three-run sequential comparison confirms median CPU of 69.23 seconds
on baseline versus 79.34 seconds on the broad candidate (+14.6%). The
current narrowed candidate is being measured separately. A passing
benchmark threshold is not proof of neutrality.
The remaining unchanged watch cases include github_10063_heap, both
lib_expf_false and lib_sinf_false, mem_store_chain_reads and github_302.

Complete array runs include their textual counterexamples, one run per
binary and task under 180 CPU seconds and 6 GiB address space:

| Task | Baseline CPU s | Candidate CPU s | Outcome |
| --- | ---: | ---: | --- |
| array_ptr_single_elem_init-2 | 13.79 | 13.74 | FAILED on both |
| copysome1-1 | 10.95 | 10.71 | SUCCESSFUL on both |
| copysome1-2 | 14.26 | 14.70 | FAILED on both |

These single comparisons support no large regression on the original
#669 targets; they are not claims of a general speedup. The complete
counterexample sections match byte for byte for both failing tasks:
95,734,250 bytes (SHA-256
661dca9348ea24c9a2bca26bd0f085fdf0db337db31fbff215eb63ed7f5a8254)
and 99,756,825 bytes (SHA-256
f991b8ef6f38d9ba6016d4ceee5074e31f0d1d5c17e763d19ce90c91f6cf85fa),
respectively. This retains #669's counterexample-generation benefit.

Follow-up issues: #723.

## Review status

The PR is a draft while the narrowed candidate is validated and the
32_floppy slowdown is investigated. The broad candidate is not the final
proposal; its favorable #723 result alone does not settle the trade-off.

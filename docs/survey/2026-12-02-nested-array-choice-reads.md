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

Two later versions narrowed this rule. The first let nested reads differ
but required the outermost choice to resolve to the same value on both
sides; it rebuilt every nested choice before comparing them, so a read
whose sides then differed left those terms in the term table. The final
version decides first: under the first join it walks each side past its
stores at other indices, and only when both reach the same array (the
#723 case: both sides of the join that wrote var_1_13 reach the join that
wrote var_1_5) does it rebuild that array's inner joins, after a dry run
finds that every one of them resolves. Sides that reach different arrays
read as before #723, building nothing.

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

The broad candidate first: the eight-case regression benchmark reports
no regressions by its thresholds. A single side-by-side 32_floppy measurement is slower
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

## Final version

On the 10.10.0.2 box's performance cores (tests/bench.py side by side,
box/perf), main 4edf157b against the final version 3089c49b, and the
narrowed version d6ff283e against it:

| Test | main | narrowed | final |
| --- | ---: | ---: | ---: |
| hardness_kloop_25_1loop_file-163 (CPU) | 50.23 s | 0.03 s | 0.03 s |
| esbmc/32_floppy (wall) | 28.19 s | 27.30 s | 27.92 s |
| esbmc-unix2/27_exStbFb (wall) | 52.21 s | 171.50 s | 80.60 s |
| esbmc/11_cars (wall) | 31.37 s | | 30.86 s |

The hardness task's bound-1 formula is the narrowed version's (17
definitions, no division or select). 32_floppy is flat on this machine;
the broad candidate's slowdown does not recur. github_10063_heap,
lib_expf_false, lib_sinf_false, mem_store_chain_reads and github_302 are
unchanged. 27_exStbFb's bound-8 formula keeps its 9,777 definitions and
518 stores, its memory arrays arranged with fewer ites (443 against 479):
reads that see through nested joins let memory joins keep more bytes,
and Bitwuzla takes longer on the result, as it did on #703's equivalent
formula. Its violation is found at bound 5 in 3.9 s; the skipped bounds
that make it solve bound 8 are #715.

The full suites pass on the final version: 1,368 Vereda tests and all
imported tests but esbmc/deep_binary_chain_pass, which fails on that
machine on main too.

Follow-up issues: #723, #715.

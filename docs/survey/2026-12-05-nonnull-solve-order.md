# The framebuffer slowdown came back from the order of the checks

Issue #699, PR #842, after merging main at 60be228b (#838, #890, #891, #899
and others). LLVM 23.1.6, camada 0.27, Bitwuzla 0.11.1. Measured on cores
60-69 of the shared host, one run per core.

After main got faster, esbmc-unix2/27_exStbFb (no flags) again cost the PR
more than main: 74 checks, solve 237 s, peak 1,860 MB, against main's 70
checks, 86 s, 789 MB. Walk time was the same, 2.8 s. Running the PR's binary
through main's vereda.py gives main's numbers, so all of it comes from the
recovering nonnull handlers that -fsanitize=nonnull-attribute adds.

## What the solver pays for

Nothing in the formula. The bound-8 dumps (--max-k-step 8 --dump-smt-only)
of main and the PR have byte-identical declarations, definitions and base
constraints; the violation OR has the same 1,644 leaves, two of them in
another place. Dumping each check's term on its own shows where the four new
checks go. At strcmp(argv[i], "-fb") (line 334) and sscanf (line 410) the
nonnull check takes the place of the model's null-dereference check: the
path ends past a failing handler, so the model's own check of the argument
folds to false, and the nonnull check has the same term. At the two
atoi(argv[i+1]) calls (lines 352 and 366) the model's check has four leaves
on main: the first read of the argument in each of two loop iterations, and
the read after atoi's whitespace loop. On the PR the nonnull check takes the
first two and the model's check keeps the last two, so one check becomes
two. Those last leaves can never hold (each path out of the loop went
through the first read and its not-null fact) but the term builder does not
see it through the loop's join.

So the PR solves the same leaves in 56 groups instead of 54. In single-
property mode, bound 8 goes through decideNonIncremental, which asserts the
balanced OR of the groups and then searches for the lowest failing one.
Timing each query: main's first, satisfiable, query took 64 s and the search
17 s; the PR's first query took 223 s and the search 7 s.

That first query depends on the order of its disjuncts, not on their number.
Shuffling or reversing the groups of the unchanged binaries (an experiment
only, not kept):

| Order | main, first query / solve | PR, first query / solve |
| --- | ---: | ---: |
| as built | 64 / 83 s | 223 / 235 s |
| reversed | 442 / 453 s | 49 / 78 s |
| shuffle seed 1 | 235 / 291 s | 413 / 426 s |
| shuffle seed 2 | 307 / 330 s | 67 / 107 s |

Main's 86 s is a fortunate order of this query; the PR changed the order,
not the work. Merging the PR's checks by property and location before
solving gave a 67 s first query but a 228 s total, so the grouping alone
does not explain it either.

## The change

__vereda_check_deref now passes its null term through the path's facts
(Encoder::assuming), as __vereda_check_call and the bounds check already
do. A pointer the path found not null, by a branch, the handler's
continuation or an earlier dereference check that ended the failing paths,
leaves no null check. The atoi model's later reads then fold, on main as on
the PR, and every nonnull check stays: on this fixture the PR and main
(with the change) build the same 55 checks with the same terms in the same
order, and the PR's checks at lines 334, 352, 366 and 410 are the nonnull
ones. The violated check is still the null dereference at line 146 of rect,
now numbered rect.null-pointer-dereference.2 instead of .5, because rect's
folded rereads no longer take numbers.

## Measurements

Fixture, fix (PR plus the change) against main, four runs each on cores 60
and 61, alternating which binary ran first:

| Run | Fix: walk / solve / peak | Main: walk / solve / peak |
| --- | --- | --- |
| 1 | 2.9 s / 89.4 s / 794 MB | 3.0 s / 89.8 s / 725 MB |
| 2 | 2.8 s / 89.2 s / 809 MB | 2.8 s / 89.0 s / 747 MB |
| 3 | 2.8 s / 83.7 s / 789 MB | 2.8 s / 85.0 s / 768 MB |
| 4 | 2.7 s / 82.3 s / 802 MB | 2.8 s / 82.4 s / 758 MB |

The fix has 55 checks, main 70, the PR before it 74. Peak memory is about
5% above main's. The fixed query is no less sensitive to order: reversed it
took 420 s, shuffled 274 s and 76 s. Any other change that reorders this
fixture's checks may move it again; it is a fragile benchmark rather than
a measure of the nonnull checks.

uthash_SFH_test9-2.i with --unlimited-k-steps, fix against main, one run
each on cores 62 and 63 in both orders: 103.0 / 100.4 s against 101.0 /
101.5 s wall, peak 518 / 516 MB against 499 / 513 MB, both SUCCESSFUL with
40 checks. The 17 unreach-call guardrails do not reach the changed code
(__vereda_check_deref returns before it when pointer checks are not
counted) and were not rerun.

Vereda's own suite passes (1,755 tests, one existing skip), as do the 109
nonnull, fnptr, lib_unused and github_8693 tests and 804 imported tests
matching null, str, ptr, deref, atoi, mem or lib.

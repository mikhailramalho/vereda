# Bench baselines for stacked pull requests (#1231)

The benchmark job checks out its merge commit's first parent as the base.
For a stacked PR this can be another PR's branch. When that commit had no
run on main, the cache search used `git diff-tree` to decide whether it
changed only documentation. That command hides merges' changes by default,
so it could skip a code-changing merge and use an older main binary and
statistics with the lower PR's newer fixtures.

The search now compares each commit explicitly with its first parent,
without rename detection. A code change or unreadable diff stops the
search and uses the existing exact-base build and test fallback. Only
documentation-only changes may reuse an older run.

Eleven offline tests execute the actual workflow shell with local git
histories and a mocked artifact service. They cover normal and stacked
bases, documentation merges, exact matching runs, renames, shallow history,
failed diffs and missing artifacts. The original shell fails two of them;
the corrected shell passes all eleven. No verifier code changes.

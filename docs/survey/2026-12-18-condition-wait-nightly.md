# Condition waits in the December 18 nightly

[Issue #2124](https://github.com/mikhailramalho/vereda/issues/2124)
asked which tasks still stop at the spurious-wakeup diagnostic. The
[sequential k-induction run](https://github.com/mikhailramalho/vereda/actions/runs/50214903196)
at `89c52dcaf` includes the predicate summary from
[PR #2134](https://github.com/mikhailramalho/vereda/pull/2134).

I searched all 39,201 task logs in the 109 nested `.logfiles.zip` archives
of the results artifact for either `unbounded condition-wait` or
`spurious wakeups`. Neither string occurred. The 39,201 BenchExec result
rows also had no matches. A timeout can hide a later diagnostic.

I matched the ten task and property pairs from the
[earlier scan](2026-12-17-condition-wait-predicates.md) by YAML basename
and property. Each previously stopped at the diagnostic. One now has a
correct verdict. The other nine hit the 60-second limit. The table shows
the last reported phase for each timeout.

| Task | Property | Result or last phase |
| --- | --- | --- |
| cond-gate-early-close | no-data-race | Correct FALSE_DATARACE in 4.10 CPU seconds |
| cond-gate, cond-countdown-latch, cond-readers-writer-two-cvs | no-data-race | Solving bound 3 |
| handover-job-queue, rw-monitor | no-data-race | Solving bound 3 |
| monitor-reserve-commit | no-data-race | Solving bound 7 |
| monitor-rotation | no-data-race | Walking bound 7 |
| 43_NetBSD_sysmon_power_sliced-pthread | no-data-race | Solving bound 7 |
| 43_NetBSD_sysmon_power_sliced-pthread | unreach-call | Solving bound 3 |

For example, monitor-rotation spent 52.914 seconds solving bound 3 before
reporting that loop 1 in `member` at line 22 needed a larger bound.
The NetBSD race check spent 40.872 seconds walking bound 7 before starting
the solver. The last phase alone does not establish where most time went.

These results reproduce the earlier scan's verdicts. They give no new
example requiring a broader wait reduction. The existing summary still
needs its guard against observable mutex reacquisitions, and enclosing
loops still need independent coverage.

# Preserve solver order for fresh allocations that succeed when reached

The first version of #2741 delayed even the fresh placement chain before
any free. On esbmc/github_223 all allocations precede every free and
succeed whenever reached. The solver lost the original placement rows
during the real run even though the exact dump still emitted them.
The failure at bound four took 105.38 CPU seconds overall against
82.62 on the base with diagnostic switches off.

Flushing every fresh placement fixed that slowdown but coupled expensive
allocation choices to unrelated checks. Flushing only unconditionally
reached placements still slowed github_223. The existing success term
distinguishes a control-flow guard from a choice of allocation failure.
When success is certain on reaching the call and no reuse is possible,
assert the chain rows in order, keeping the observation tracking active.
Later reusable ranges still see earlier neighbours and keep the lifetime
map from placement. A later guaranteed allocation can flush earlier
conditional rows too. No scheduling or thread policy changes.

With the same Release configuration and --force-malloc-success the
three matched github_223 runs all gave FAILED.

| CPU seconds | First | Second | Third |
| --- | --- | --- | --- |
| Base with diagnostics off | 66.37 | 66.43 | 60.14 |
| Updated | 66.33 | 65.93 | 60.17 |

All 90 uthash verdicts recovered by the first version still matched,
with a maximum of 18.02 CPU seconds. The two traced FNV cases cost more
than in that version. Cleanup took 6.49 seconds and 205 MiB, overflow
11.08 seconds and 522 MiB. Both used to exceed the measurement limits
on the base. The address and reuse selection passed 119 tests with four
known skips.

Follow-up issues: #2647

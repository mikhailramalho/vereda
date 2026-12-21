# Check the first claim with deferred address order

The [retained solver probe](2026-12-21-retained-walk-first-claim.md)
excluded deferred address order. After merging fe90d78e8 into #2323,
`esbmc/github_939` took this excluded path. Its first bound had 287
checks, 234 distinct safety groups, two earlier walk queries and an active
order literal. The first group tests whether the argument of det2 is null.
The walker finished in about two seconds. The solver then received the
entire phase, including paths through the rest of the matrix code.

## Probe and fallback

Keep the original conditions for a retained solver, a single requested
failure and multiple pending safety groups. Without deferred order, keep
the existing assumption probe. With deferred order, renew the backend
and assert the order and first group directly. This gives preprocessing
both assertions together with the replayed global constraints.

A SAT model under the stronger order is valid for the underlying layout.
The first pending group has no earlier pending group. As in the grouped
path, check for an exact-order retry before using the validated model to
report a failure. If the probe is UNSAT or inconclusive, renew again to
discard both assertions and retry the entire phase in the original
order. No claim becomes proved from the probe. This costs a query and
two renewals on a miss and can lose useful search state. The tests cover
a hit, a later failure, an inconclusive query and a first failure that
requires reversing the order.

## Measurements

The earlier [CI run](https://github.com/mikhailramalho/vereda/actions/runs/50861508944)
skipped the promoted CORE case after 300.08 seconds. Bench never ran.
Using the same `--function det2 --incremental-bmc` input and a 4 GiB
address-space limit, main fe90d78e8 and merge 9477faca9 both exceeded
300 seconds locally during the final solve. The matching main binary
used the main solver translation unit linked against the same build.
The only other source delta was an unused inline getter. The merged
binary with `--fresh-solver` alone also timed out.

Single diagnostic runs on separate pinned cores gave the following
results. All completed runs reported `det2.null-pointer-dereference.1`
at line 5224. The machine was shared, so the timings are approximate.

| First group and order | Final solve (s) | Vereda total (s) | Peak MB |
| --- | ---: | ---: | ---: |
| Assume both on the retained solver | 169.601 | 172.050 | 883 |
| Assert both on the retained solver | 134.005 | 136.738 | 850 |
| Assume both on a renewed solver | 206.529 | 209.127 | 932 |
| Assert both on a renewed solver | 0.257 | 2.674 | 327 |

The patched CTest passed in 4.43 seconds with its normal 300-second
budget. Two mirrored runs through the test harness on CPU 30 used a
shorter 15-second cutoff after reproducing both full timeouts. The
order was main, merge, patch, patch, merge, main. Both baselines timed
out each time. The patched runs took 4.036 and 3.829 seconds wall,
2.524 and 2.334 seconds walk, 0.296 and 0.284 seconds solve and 325 MB
peak. Both produced the expected FAILED verdict.

Use the RelWithDebInfo build and dependencies from the original survey.
From the patched root set BIN to each absolute binary path and CLANG to
LLVM 23.1.6 clang. Use 15 in place of 300 for the short comparison.

```sh
taskset -c 30 tests/run.py --vereda "$PWD/vereda.py" --bin "$BIN" \
  --clang "$CLANG" --timeout 300 --memory-limit 4096 --run-index 1 \
  "$PWD/tests/esbmc/github_939/main.c"
```

A paired default `32_floppy` control on CPU 35 kept the same failure at
line 2155. The merged and patched builds took 75.926 and 72.044 seconds
respectively and retired 235.881 and 235.848 billion user instructions.
Both retain the original assumption probe because there is no deferred
address order in that query.

Two mirrored pairs per input on CPU 38 reproduced the framebuffer
failure at line 4218 and the array_4 proof. The corresponding median
instruction counts in billions were 6.797 and 6.794 for the framebuffer,
19.173 and 19.170 for array_4. The machine load varied substantially,
with array_4 taking between 9.95 and 16.76 seconds across these runs.

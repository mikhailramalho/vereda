# Avoid a second restricted layout query after an UNSAT probe

The [first claim probe](2026-12-21-first-claim-with-chain.md) can find a
violation quickly. On a safe program with a deferred address order it can
also lead to three queries. The solver first checks the earliest safety
group under the chain order, then all groups under that order, then all
groups in the exact layout.

After an UNSAT probe the first group can still fail in a different
layout. A later failure under the chain would need an exact check of
earlier groups to preserve the earliest witness. A proof needs exact
order too. Discard the probe assertions and go straight to the full
exact query when no bound cut can defer that proof. Keep all groups in
their original order, including the first. A large exact disjunction
can still be more expensive than rechecking individual groups for a
later failure.

When a bound can remain open, the chain query can avoid exact layout
construction for this bound. Keep it in that case. An inconclusive
probe also keeps the original fallback. Neither SAT probes nor ordinary
assumption probes change.
After merging #2353, a miss under chain order still returns UNKNOWN to
the probe caller. This prevents the reuse of an UNSAT result from the
restricted layout after switching to exact order.

## Measurements

I instrumented probe entry on d01165974 and sampled 428 SV-Benchmarks
inputs from allocation, thread, library and pointer-heavy suites. I used
their data model, default checks, a maximum k of two and a five-second
screen per input. Of the 136 successful runs, only
`goblint-regression/06-symbeq_15-list_entry_nr.i` entered the probe and
it used the ordinary assumption path. This sample gives no estimate of
a speedup on unmodified safe benchmarks.

To isolate the cost, add 16 or 64 globals to each of two safe inputs.
As in `vereda/chain_order_heap.c`, call a function at entry to main
which observes each global's address with a separate
`if ((uintptr_t)&g0 == 0x2000) __VERIFIER_nondet_int();` statement.
Use `vereda/infeasible_size_query.c` with
`--unwind 3 -DOP=4 --force-malloc-success` and
`esbmc-unix/01_malloc_02.c` with `-m32`. Both prove all checks at both
sizes. A diagnostic build with the probe disabled took 0.632, 3.360,
4.953 and 17.862 billion user instructions respectively in single runs.
The patch retains the initial probe and removes the second chain query.

The table compares d01165974 with the patch using a Release build,
LLVM 23, Bitwuzla 0.11.1, and `perf stat -e instructions:u` around
the front end. Times are Vereda totals. I ran one binary at a time on
CPU 26, reversing the order in the second pair, and averaged each
binary's results. I used four pairs for github_939 and a single pair
with query tracing for 32_floppy. Timing varied on the shared host.

| Input | Main seconds | Patch seconds | Main billion instructions | Patch billion instructions |
| --- | ---: | ---: | ---: | ---: |
| Size query, 16 | 0.121 | 0.088 | 0.754 | 0.635 |
| Size query, 64 | 0.788 | 0.681 | 3.824 | 3.371 |
| Mutex, 16 | 1.664 | 1.438 | 6.098 | 5.410 |
| Mutex, 64 | 6.897 | 6.616 | 21.479 | 19.424 |
| github_939 | 2.535 | 2.957 | 10.999 | 10.996 |
| 32_floppy | 84.393 | 68.356 | 239.746 | 239.766 |

The controls still report the null dereferences at det2 line 5224
(`--function det2 --incremental-bmc`) and DriverEntry line 2155
(default options). The mean final solve for github_939 was 0.281 s
on main and 0.280 s with the patch. Instruction counts on both
controls changed by less than 0.1%.

Follow-up issues: none

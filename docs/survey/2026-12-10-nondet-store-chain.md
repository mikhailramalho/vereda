# A chain of nondet global stores: not quadratic

Issue #1319 reported that a chain of 16,000 `if (__VERIFIER_nondet_int()) g0 = i;`
statements (the `intervals1` probe from #1246's generator, one static global read
once at the end) took 34 s, four times longer per doubling, with or without
`--k-induction`. It does not reproduce. On main (4e10a8a4), on the #1246 branch
binary (based on a6952a15) and on the main checkout's build (41b61334), the probe
grows linearly and takes under 2.2 s at n = 16,000. Times are wall clock through
`vereda.py`, on three cores of the main machine, all verdicts SUCCESSFUL:

| n | default | `--k-induction` | IR preparation | walk |
|---:|---:|---:|---:|---:|
| 2,000 | 0.32 s | 0.36 s | | |
| 4,000 | 0.52 s | | | |
| 8,000 | 0.94 s | 1.11 s | 0.20 s | 0.49 s |
| 16,000 | 1.83 s | 2.20 s | 0.46 s | 0.98 s |
| 32,000 | 4.39 s | 4.92 s | 1.10 s | 1.92 s |

The walk doubles with n. IR preparation grows 2.3 to 2.4 times per doubling, the
LLVM passes on one function with n branches, which is still small at these
sizes. A flat `perf` profile at n = 32,000 has no symbol above 6%: term lookups
and range queries in the encoder, the IR lexer and mem2reg.

Variants tried, all linear: the global made non-static, the global kept in
memory by a `noinline` reader, `-m32`, `--ub-checks`, `--overflow-check`,
`--no-incremental-bmc`, and each SV-COMP property file (unreach-call with and
without `--k-induction`, termination, no-overflow, valid-memsafety,
valid-memcleanup). The many-globals shape (`intervals`) is linear too without
`--k-induction`; with it, it is #1317's quadratic interval states, already
tracked. The 34 s figure was most likely measured on another binary or probe
that no longer exists, so there is nothing to change.

The #1246 scripts also ran the binary directly on the `.ll` that `--keep-ir` kept
(`intervals1_16000.c.ll`, 13.9 MB); that route is linear too: 0.57 s at 4,000 and
2.05 s at 16,000, with or without `--k-induction --explicit-state-search=false`.

Follow-up issues: none.

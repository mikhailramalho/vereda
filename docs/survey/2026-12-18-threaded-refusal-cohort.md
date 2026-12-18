# Rechecking the original thread refusals

For #2072, match both ReachSafety-Concurrency shards of
[Vereda run 49973052952](https://github.com/mikhailramalho/vereda/actions/runs/49973052952)
against the unreach-call Concurrency XML from
[ESBMC run 49031572327](https://github.com/esbmc/esbmc/actions/runs/49031572327).
Keep Vereda logs containing both `VERIFICATION UNKNOWN` and
`Thread encoding unavailable`, then restrict to tasks with ESBMC category
`correct` and CPU time at most 100 seconds. The five counts in the issue
sum to 45 distinct tasks. Its title says 44.

Run Vereda 5a7b0c6cb in Release mode on SV-Benchmarks eb5dbd4c217.
Use each YAML input and data model with unreach-call, default incremental
BMC, up to ten concurrent runs, 4 GiB address space per run and 100 seconds
wall time. No log contained a thread refusal. Every completed verdict
agreed with the corresponding YAML expectation.

| Original refusal | Tasks | TRUE | FALSE_REACH | Timeout |
| --- | ---: | ---: | ---: | ---: |
| Unresolved indirect call | 16 | 12 | 4 | 0 |
| Excluded operation | 10 | 6 | 4 | 0 |
| Mutex initialization or storage | 8 | 2 | 6 | 0 |
| Library call | 8 | 1 | 6 | 1 |
| Symbolic barrier count | 3 | 1 | 2 | 0 |

The three puts cases now pass the call. The two longer stack inputs
reached their expected failures in 8.22 and 7.52 seconds. The incremental
run of `pthread/stack-2` timed out while walking bound three. A separate
run with `--unwind 3` reached its expected FALSE_REACH in 9.62 seconds.
This confirms the original model coverage without changing the verifier.

Follow-up issues: none

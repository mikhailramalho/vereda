# Distribute native SC acceptance replays

The native suite hit the 240 s CTest timeout on main in Actions run
51179999204. On 98d570955 with LLVM 23.1.6, its subprocesses took 185.2 s.
Sanitized builds took 119.2 s, IR generation 1.1 s, six intentional waits
60.1 s and ordinary executions 4.8 s. The runner does not invoke Vereda.

Six CTest groups distribute blocking cases independently of ordinary cases.
Each currently gets one blocking test and five imported replays. Each keeps
its own temporary directory. Standalone invocation still runs all cases
and optional benchmarks. The existing compiler and execution limits and
240 s CTest timeout remain in force per group.

With four workers the six groups passed in 63.99 s, individually taking
30.52–31.54 s. Their combined output matched all 445 distinct baseline
case results exactly once, including eight compile-only cases. The CI
partitioner with empty historical stats assigned the six names to four
shards in counts of 2, 1, 1 and 2 on the configured local inventory.
The actual assignment depends on main's timing stats.

Follow-up issues: none

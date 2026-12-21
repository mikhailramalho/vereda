# Memory for SC admission on large symbolic byte ledgers

The two work-stealing queues in the #2327 survey reach a required shared pointer escape check immediately after an optional mutex audit. On main `c5bdd0a9f`, the first admission query after linking the SC schedule exhausted a 3.5 GB address-space budget. The audit itself completed. Sampling the first queue with `perf record -e cycles:u` showed Bitwuzla spending 11% of user cycles in AIG unique-table lookup and resizing alone.

## Encoding

One symbolic address puts every shared byte in the same potential alias class. The second queue had 1,160 memory reads with up to 720 candidate writes before address filtering at bound four. A read can require a comparison, a value match and a clock bound per write. Screening pairs by constant low address bits alone still exhausted memory on the first queue.

For a large symbolic class, keep an array per writing thread indexed by the complete object/offset address. A guarded write updates one byte with its value, provenance and exact instruction clock. Disabled writes leave the array unchanged. Keep the state after each writing instruction. All bytes of that instruction share its clock.

In a fixed interleaving the writes of each thread before a read form a prefix. Program order determines the local prefix. The comparisons used for SC ordering determine each foreign prefix. Selecting the byte in the last snapshot of each prefix gives that writer's last enabled matching store. Its clock is zero if no such store exists. Taking the maximum over writers gives exactly the latest preceding store, including across overlapping accesses. With no store use the read's initialization, rejecting an enabled read with no source. An RMW observes the prefix strictly before its own clock. The SC constraints and required admission checks still apply.

Use snapshots above 65,536 potential read/write pairs to keep the cost of array reasoning off small queries. This is an encoding choice only. Uniform address and value widths are required. Concrete spans, common-value stores, mixed widths and synchronization events keep their existing paths.

## Reproduction and limits

Release builds using Clang and LLVM 23.1.6. For each `pthread-complex/workstealqueue_mutex-{1,2}.c` in SV-Benchmarks, save the bitcode passed to the verifier by `vereda.py --max-k-step 4` with the default 64-bit target. Use the same bitcode on each side with a pinned CPU per input. Run main first for queue 1 and the change first for queue 2.

```sh
VEREDA_TRACE_QUERIES=1 taskset -c "$CPU" prlimit --as=3500000000 \
  /usr/bin/time -f '%e %M' timeout 58 "$BIN" --max-k-step 4 "$BC"
```

| Queue | Main audit (s) | New audit (s) | Main peak RSS (MiB) | New peak RSS (MiB) |
|---|---:|---:|---:|---:|
| 1 | 3.59 | 4.21 | 2,561 | 1,322 |
| 2 | 3.71 | 3.53 | 2,570 | 1,332 |

Main ran out of memory after 37.66 and 38.85 s. Both new runs stayed inside the memory budget until the 58 s timeout. All four stopped in query 34, the shared pointer obligation. No run produced a verdict. The figures measure peak usage up to those stops and do not establish a speedup or a bound on memory at completion.

The benchmark metadata requests ILP32 and the data-race property. Repeating with `-m32` and `--property no-data-race` under the same address-space cap and a 32 s timeout, queue 1 used 2,071 MiB on main and 822 MiB with snapshots. Queue 2 used 2,092 and 758 MiB. All four reached query 265 and timed out without a verdict.

## Controls

The SC unit test models a block write and read competing with a guarded RMW at a symbolic address. It checks the full byte and provenance against an independent ordering predicate, and requires satisfiable enabled and disabled schedules.

A generated control initialized 64 volatile pointer slots to one global, had one worker change a symbolic slot to a second global, then counted matches after join. With all accesses written out, both builds proved that the count was one and refuted the zero-count twin at both pointer widths. The 32-bit proof took 23.13 and 20.94 s, with peak RSS up from 273 to 294 MiB. The 64-bit proof took 50.65 and 53.75 s, with peak RSS down from 479 to 459 MiB. The false twins finished in 1.10 s each at 32 bits and 2.90 and 2.00 s at 64 bits. These are individual observations. Array reasoning can cost more on a given input.

Follow-up issues: none

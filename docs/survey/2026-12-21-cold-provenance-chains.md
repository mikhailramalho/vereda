# Consume a cold provenance store chain once

After #2338 and #2347, a 130 s profile of vmwgfx main3 on `d01165974` spent 81.6% of user cycle samples in `Terms::stored`, `Memory::collectCandidates` and `Terms::nodeSlow`. On a chain of constant stores the candidate collector looked for a cached base under the whole chain. If it could not build summaries from that base, it fell back to visiting the first store and scanning the remaining chain all over again.

The miss path now consumes the scanned prefix. Each stored value already passed the constant and integer-origin checks. The traversal collects those IDs, marks the stores visited and schedules the remaining base once. This preserves the fallback for unexplained leaves and follows choices and symbolic stores normally. No partial summary enters the cache. A previously visited array also ends the scan, since its contributions are already collected or pending in the same traversal. A cold chain takes linear traversal work before the usual final sort and deduplication.

The 32-bit and 64-bit provenance candidate test now hides two private object IDs behind repeated stores of a third ID. Linked with the old memory implementation, it timed out at 60 s. With the change it passed in 0.77 s, checking all three IDs, exposed fallbacks and unrelated private objects.

## Measurements

Release build, LLVM 23.1.6, pinned processes on a shared host, with `perf stat -e instructions:u` around the front end. The SV-Benchmarks inputs were `ldv-linux-3.4-simple/*vmwgfx*main3*.i`, `ldv-consumption/*vmwgfx*main2*.i` and `ldv-consumption/*ttm--ttm*main5*.i`. Flags matched #2338, `-m64 --unwind 1 --no-unwinding-assertions --property unreach-call`. The full vmwgfx runs used a 300 s timeout, an 8 GiB address-space limit and cycle sampling at 499 Hz.

| Input | Main wall seconds | Change wall seconds | Main / change user instructions (billions) | Result |
|---|---:|---:|---:|---|
| main3 with `--dump-smt-only` | 226.91 | 39.66 | 662.84 / 78.96 | Identical SMT |
| ttm main5 | 5.61, 7.64 | 6.11, 5.71 | 18.63 / 18.23 mean | SUCCESSFUL at this bound |
| `tests/esbmc-unix2/27_exStbFb.c` with default flags | 1.98, 2.92 | 1.97, 2.31 | 6.79 / 6.78 mean | FAILED on both |

The main3 dump used 2,708 / 2,727 MiB peak RSS. The SMT from `(set-logic` through `(exit)` had SHA-256 `d6e8e312a70b8e184f8770bc22d82640e21ec394aba20e30f30626730c226d02`. Controls ran in alternating order (main, change, change, main). Wall times varied under contention.

Neither full input produced a verdict. On main3 the walk dropped from 210.58 to 23.26 s with the same 740 symbols, 727 objects and one check. Main timed out in Bitwuzla at 300 s. The change hit the address-space limit during solving at 139.94 s, and also at 230.44 s with a 16 GiB limit. AIG unique-table lookup and resize accounted for 39% of user cycle samples in the 8 GiB run.

Main2 timed out during the walk on both builds (6,568 / 6,351 MiB peak RSS). Disjunction, signed ranges, fast implication and shape checks were the largest costs on main. An instrumented walk saw 43.7 million edge merge attempts for 96,729 resulting edges in the 54th pointer graph. The change here targets the independent candidate traversal cost.

A diagnostic 4,096-slot cache of ordered guard joins reduced a main2 prefix (stop on entry to pointer graph 40) from 335.48 to 229.87 billion user instructions and from 81.40 to 68.41 s. Both runs retained 5,523,622 records. The full cached run exhausted the 8 GiB limit during the walk at 259 s. With no verdict and substantial growth in retained terms, I left this separate experiment out of the change.

Follow-up issues: none

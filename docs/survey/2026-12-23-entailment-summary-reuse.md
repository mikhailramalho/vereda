# Reuse evicted guard summaries

The eight most recent guard summaries work well for repeated literal lookups.
On the SV-COMP `ldv-consumption` stv090x main0 input, 14,992 of the first
23,580 calls to `buildEntailSet` repeated an earlier guard. All 7,230
repeated incomplete builds were 64 to 127 promotions apart.

## Design

Check a second map only when promoting a guard. Move the summary and its
exactness bit together. A miss in a partial summary still runs the pair
search. The existing hot slots, eligibility checks, and traversal budgets
stay unchanged. In particular the recursive collector never probes the
larger map. An earlier experiment with an indexed cache for intermediate
nodes slowed vmwgfx (see the December 20 walk speed survey).

The summary depends on immutable Boolean structure. Solver assertion
rollback leaves the term arena intact, and releasing walk tables drops both
caches. The map and its nested sets share a byte allowance equal to the
pair cache's payload (384 KiB here). Crossing it frees the map. This bounds
storage even when many large conjunctions have overlapping prefixes.

## Measurements

Compared GCC 15 Release builds with LLVM 23 and camada 0.27 on main
`c8c843f88`. The driver runs used `-m64 --property unreach-call --unwind 1
--no-unwinding-assertions` with an 8 GiB address-space limit. For stv090x
two local measurement builds counted promotions immediately before the
cache replacement and sampled process CPU and arena size every 5,000
promotions. No measurement stop or counter is in the patch.

| Order at 50,000 promotions | Main CPU seconds | Reuse CPU seconds | Main peak KiB | Reuse peak KiB |
| --- | ---: | ---: | ---: | ---: |
| Main first | 39.50 | 31.61 | 1,603,484 | 1,604,116 |
| Reuse first | 38.78 | 32.53 | 1,603,576 | 1,604,936 |

Both orders had exactly 4,652,871 entries at the final sample. The first
49,999 promotions called the builder 49,999 times on main and 19,616 with
reuse. In the uninstrumented 120-second runs both were still walking.
Peak RSS there rose from 3.21 to 4.44 GiB at different amounts of work.

A further paired run sampled every 5,000 promotions up to 125,000.
The builds had identical term counts at all 25 points, ending at 7,804,169.
Process CPU fell from 75.44 to 56.30 seconds, with 124,999 and 52,369
summary builds respectively. Peak RSS at this matched point was 2,655,428
and 2,655,408 KiB. The speedup therefore applies to a measured walk prefix.
Neither version completed the driver.

Other paired runs on a shared host used the same CPU for each pair.
The vmwgfx main3 walk took 13.62 and 13.45 seconds and both builds reached
the solver. Both vmwgfx main2 runs were walking at 25 seconds, and both
incremental sgi-gru runs reached k = 2 there. No new verdict or bound.

| Imported test | Main wall seconds | Reuse wall seconds | Main peak MiB | Reuse peak MiB | Both |
| --- | ---: | ---: | ---: | ---: | --- |
| github_939, median of four per build | 3.45 | 3.60 | 323 | 323 | FAILED at k = 1 |
| 32_floppy | 46.35 | 48.45 | 1238 | 1238 | FAILED at k = 1 |
| incremental-26 | 115.81 | 109.81 | 898 | 941 | FAILED at k = 8 |

The first-bound SMT dumps matched byte for byte on github_939, 32_floppy
and vmwgfx main3. Only 26 promotions occurred in the github_939 baseline.
The timing differences in the controls are small relative to host noise.

## Checks

The condition-literals test now evicts and restores guards with different
shared facts and includes a partial summary requiring the fallback.
The 799 Vereda guard, havoc, opaque, address, provenance, pointer and
entailment checks passed. The guarded witness test used clang 23 directly
after CTest passed the build's GCC compiler to the frontend.

Follow-up issues: none

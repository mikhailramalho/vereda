# Repeated pointer guards and range operands

On main `835a38369`, sampling user cycles at 299 Hz for 300 s on LDV vmwgfx main2 put 9.38% of samples in `srange`, 7.91% in `disjoin`, 6.77% in `shapes`, 6.07% in `entailsFast` and 4.98% in `rangeOf` (self time). Most sampled range walks came from `given` checking whether a branch condition simplifies an arm of a choice in `readArrays`.

## Repeated joins

In pointer graph 54, ordinary provenance candidates generated 43,372,328 edge contributions. Every path conjunction there had a true operand or identical inputs. Of 36,232,222 joins into existing non-true edges, a diagnostic table of 4,096 slots recognized 36,204,653 ordered pairs.

The change keeps only the last ordered pair and its result within one pointer graph. A hit repeats the same implication and join on the same immutable terms. Object identity, path and provenance affect which terms arrive, but the join sees only those two terms. Insertion still stores the incoming condition and false inputs still contribute nothing. A broad candidate set uses its path directly where the old conjunction had true on the right.

Through graph 39, the single entry and removal of trivial conjunctions cut user instructions from 344.48 to 210.01 billion. A 64-slot variant took 208.82 billion. The single entry avoids sizing a table and hashing terms. This change alone reached the 8 GiB address-space limit after 252.76 s during the full walk.

## Range walks

In the same prefix, an 8,192-slot diagnostic cache recognized only about 9% of repeated requests to simplify an arm under an identical condition and polarity. I dropped that approach.

Both signed and unsigned walks used to schedule children, then repeat their classification and cache probes when revisiting the parent. Each stack entry now records a node pointer only when it schedules children. The parent resumes after its children. Duplicate children still check the cache on first visit. Node pointers remain stable in the entry deque. A suspended read saves its values alongside other pending reads, except when the caller already supplies them. The operand order, separate budgets and fallback to global ranges are unchanged. A regression squares a nested read and checks both the hull and the count of index queries.

## Measurements

Release builds with LLVM 23.1.6 and Bitwuzla. Each pair used the same CPU. Times include the front end and varied with machine load. Instruction counts are user instructions from perf stat. Two timings per column indicate main, change, change, main order and mean instruction counts. LDV runs used `-m64 --unwind 1 --no-unwinding-assertions --property unreach-call`. The prefixes exit on entry to the indicated call of `Memory::pointers`. Main2 and ttm main5 are from ldv-consumption, main3 from ldv-linux-3.4-simple.

| Input | Main seconds | Change seconds | Billion instructions, main / change | Outcome on both |
|---|---:|---:|---:|---|
| vmwgfx main2 before graph 12 | 12.52, 8.65 | 9.26, 6.93 | 28.53 / 21.56 | Diagnostic stop |
| vmwgfx main2 before graph 40 | 89.88 | 54.98 | 344.48 / 201.10 | Diagnostic stop |
| vmwgfx main3 with `--dump-smt-only` | 45.58 | 40.88 | 81.19 / 79.29 | Identical SMT |
| ttm main5 | 1.30, 1.30 | 1.31, 1.31 | 1.580 / 1.575 | SUCCESSFUL at this bound |
| esbmc-k-induction/trex01 with `--k-induction` | 2.20, 2.21 | 2.00, 2.00 | 3.578 / 3.514 | SUCCESSFUL |
| esbmc-unix2/27_exStbFb, defaults | 4.73, 3.81 | 4.12, 3.81 | 6.894 / 6.898 | FAILED |
| esbmc/32_floppy, defaults | 65.17 | 70.39 | 236.50 / 236.46 | FAILED |
| loop-acceleration/array_4.i, 32-bit incremental unreach-call | 3.11, 3.11 | 3.21, 3.51 | 5.611 / 5.614 | UNKNOWN |

Peak RSS before graph 40 was 2,095,968 / 2,094,284 KiB. Main3 peaked at 2,759,640 / 2,763,184 KiB and produced identical SMT with SHA-256 `fdb855a80d869ec5067d7daf0888e08b7f5e02da1e7e6f9fea644e9b36cd0f2b`. The violation witnesses for `array_fold_count_false` matched at 32 and 64 bits after excluding timestamps and UUIDs.

The full main2 walk timed out at 300 s under an 8 GiB address-space cap on both builds, with peak RSS of 5,065,552 / 7,197,712 KiB. These runs cover different amounts of work. The separate ldv-linux-3.7.3 vmwgfx main17 and main3 inputs also timed out at 120 s on both builds. The prefix savings establish no new verdict. The 884 focused regressions included 880 passes and four FUTURE skips.

Follow-up issues: none

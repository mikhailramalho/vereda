# Adjacent byte provenance in pointer summaries

On main `c5bdd0a9f`, a 25 s profile of the LDV consumption vmwgfx main2 task attributed 17.65% of user cycle samples to `addProvToBag` and 18.27% to `entailsFast`. The provenance array records each byte of a pointer separately. The array summary could expand the same target list and join the same guards for every byte in a store.

Each `PointerBag` now remembers its last provenance and base guard. Both must have the same term identity to skip a contribution. The base includes the path and any object-selection guard. Within one bag, the candidate targets and the exactness and integer modes are fixed during the scan. Repeating a contribution would OR the same condition into the same edges and optional read condition. The bag only accumulates conditions. Different bags, snapshots and calls to `pointers` have independent state. The scan still handles overwritten bytes and known cells before reaching this check.

I also tried grouping objects by complete update histories. On the main2 prefix it used 28.1 billion instructions with adjacent duplicates suppressed, but needed a history table and a replay pass. Remembering one pair per bag captures most of the saving with fixed extra space per bag.

## Measurement

Release builds with LLVM 23.1.6. Each pair ran on the same CPU with an 8 GiB address-space cap and an 80 s timeout. Four-run comparisons used main, change, change, main. The LDV inputs used `-m64 --unwind 1 --no-unwinding-assertions --property unreach-call`. The task names below refer to `ldv-consumption/*vmwgfx*main2*.i`, `ldv-linux-3.4-simple/*vmwgfx*main3*.i` and `ldv-consumption/*ttm--ttm*main5*.i` in SV-Benchmarks.

For the main2 prefix I instrumented both builds to exit at entry to the twelfth `Memory::pointers` call. I counted invocations of `edge` and `mergeEdge` through the first eleven calls. Instruction counts use `perf stat -e instructions:u` around the front end and verifier.

| Input | Main wall time (s) | Change wall time (s) | Result |
|---|---:|---:|---|
| vmwgfx main2 prefix | 15.02 / 14.92 | 7.41 / 7.61 | Deliberate stop before call 12 |
| vmwgfx main3 `--dump-smt-only` | 51.79 / 34.86 | 33.84 / 33.55 | Byte-identical SMT in all four runs |
| ttm main5 | 6.71 / 5.81 | 5.71 / 5.71 | SUCCESSFUL at the selected bound |
| `tests/esbmc-unix2/27_exStbFb.c` with default flags | 2.20 / 2.20 | 2.20 / 2.10 | FAILED on both |

The main2 prefix dropped from 135,772,508 to 17,494,718 edge attempts and from 74.67 to 31.78 billion mean user instructions. Peak RSS went from 323–325 MiB to 337–339 MiB. Main3 dump instructions fell from 91.92 to 85.48 billion. Its first baseline run overlapped linking, so the wall times are noisy.

Full verification of both vmwgfx inputs timed out on both builds. Main2 was still walking and main3 was solving. Peak RSS at the cutoff on main2 was 731 MiB on main and 1,697 MiB with the change. These samples cover different amounts of work. The prefix gain does not establish a time-to-verdict improvement.

The 32-bit and 64-bit pointer context test checks that either of two guards can keep a heap pointer reachable when stored at different symbolic offsets. Removing the guard comparison failed this assertion.

Follow-up issues: none

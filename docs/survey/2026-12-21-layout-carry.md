# Sharing the address endpoint and its carry

For #2305 I compared LLVM 23.1.6 Release builds after merging main
3ccdf8fd9. I linked the corresponding Terms and Memory objects from main
or the proposal into otherwise identical builds. I used tests/bench.py
with each fixture's own flags. Times are wall seconds from side-by-side
runs on a shared machine. Compare within rows.

| Fixture | Terms changes alone | Memory change alone |
| --- | ---: | ---: |
| esbmc-csmith/csmith04 | 3.32 | 9.87 |
| vereda/data_race_bytes_mutexsel_safe@run2 | 7.55 | 18.44 |

The Memory change replaced the no-carry check and the bound on base plus
size with a bound on base using the top address minus size. In csmith04
the solver took 1.21 versus 8.32 seconds. The mutex case spent 7.25 versus
18.13 seconds walking. Keeping the endpoint lets the solver share it with
other placement and separation constraints.

The endpoint alone did not settle the choice. With the endpoint restored
and the constant unsigned addition overflow fold active, return_address@run2
took 32.08 seconds against 18.50 on main. Disabling that fold in a second
experiment gave 16.79 against 19.28. Keep the native carry where the sum
itself is constrained. Leave standalone overflow checks free to use the
comparison. Unsigned borrow is already unsigned less-than, so the old
borrow node and the second pair of order probes are redundant.

Against main the final build took 3.36 vs 3.09 seconds for csmith04,
8.24 vs 8.34 for the mutex case and 21.58 vs 19.33 for return_address.
All three passed the paired benchmark. The floppy driver was noisier.
One paired run flagged 82.86 seconds against 64.09, but running it again
alongside the three variants omitting the comparison, store or overflow
folds gave 82.29 against 98.05 on main. The variants took 83.41, 100.61
and 106.67 respectively. All reported the expected violation. These
observations do not establish a speedup for the driver.

Follow-up issues: none

# Last-page bounds for heap and code addresses (#2302)

The bench job on d1e18872 reported that esbmc/github_253 grew from
4.79 to 8.29 seconds and from 349 to 538 MiB. I compared Release builds
after merging main at 3ccdf8fd9. All runs of github_253 reached bound 8
without a verdict.

| Layout | Peak RSS (MiB) |
| --- | ---: |
| Main | 331 |
| Merged PR | 454 |
| Bound only the heap objects in the otherwise unbounded chain | 507 |
| Bound both placement ranges from the first global in modules using heap allocation | 337 |

A heap object can go in the low or ordinary range. The room available
in either range depends on earlier objects. Use the existing module test
for malloc and calloc before placing globals. This keeps the original
solver problem for both ranges, including their interaction. In a paired
tests/run.py run, main took 14.14 s and the revised layout took 13.73 s.

The second vereda/return_address run also varied with how we invoked it.
The harness measured 11.40 s on main and 13.83 s with lazy bounds. With
relative input paths, the direct invocation took 37.64 s and 105.03 s.
Each fresh return address must exclude every data object. Keep the
original layout constraints for that case too.
After both changes the SMT dumps match main byte for byte for
github_253 at every bound from 1 to 8 and return_address at unwind 5.

The other controls used the same formulas before and after the heap
change. In single concurrent wall-time samples, vereda/lib_sin_false
went from 16.99 to 9.93 s and esbmc-unix2/26_exStbKey from 53.08 to
41.13 s. The latter still has its KNOWNBUG verdict. On esbmc/32_floppy
the bound-one formulas already matched main before the heap change.
The earlier arithmetic safety fix in d1e18872 covers comparisons of
masked address integers with zero. The speedup reported in the original
survey for that test therefore does not carry over to this revision.

Follow-up issues: #2240

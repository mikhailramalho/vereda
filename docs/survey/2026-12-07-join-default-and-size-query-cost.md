# Slower regression tests between 4abdd3d1 and f503a896

Two full regression runs showed 33_s3_srvr_blast_04, 32_floppy (C and the
saved IR `32_floppy.c.ll`), 27_exStbFb (C and IR), github_223, github_199
and github_1336 slower on f503a896 than on 4abdd3d1. Four commits lie
between them: #1015 (scanf), #1016 (asprintf), #1020 (grouping equal
values in multi-way joins) and #1008 (memory-size queries only where
needed). Each of the five revisions was built and every test run twice, in
opposite orders, with walk and solve times summed over the bounds.

## What reproduced

**github_1336, #1020.** Solve at bound 3 went from about 11 s to 13.6 s.
`Terms::choose` grouped equal arms and made the largest group the final
else arm. When that group is not the first arm's, the expression tests the
first arm's guard, which the pairwise join it replaced never tested; the
formula is slightly smaller (1,713 to 1,701 ites) but harder for the
solver. Keeping the first arm's value as the default, and still grouping
every other value, restores 10.3 s (from 12.6 s, in both orders). The
choice stays equivalent to the pairwise join; `memory_merge_group` now
also checks a first value that is a minority.

#1020's gains on combinations/Problem05_label40, 41, 44 and 47
(`-m32 --unwind 5`) stay: their summed mean wall time is 118.0 s before
#1020, 106.1 s with it and 98.9 s with this change. label44 alone is 1 s
(4%) slower than with #1020, still faster than before it.

**32_floppy, #1008.** #1008 stopped asking the solver for a unique memory
size when folding and path bounds cannot settle it. The walk got much
shorter (C 35 to 4.4 s, IR 49 to 8.7 s) but the final solve longer (C 66
to 106 s, IR 160 to 237 s): the removed queries had also warmed the
incremental solver under the path guard, and with `--fresh-solver` the old
binary's C solve doubles too. Net cost: about 8 s on the C test and 36 s
on the IR one. The formulas are no bigger (C 6,600 to 6,586 ites). #1008's
gain stays: em28xx's peak memory at the 60 s cutoff drops from 3,669 to
166 MiB. This is a tradeoff, not a correctness cost, and is left as it is.

## What did not reproduce

33_s3_srvr_blast_04 (198–221 s), 27_exStbFb (C 85–88 s, IR 79–87 s),
github_223 (68–71 s) and github_199 (10–11 s) show no consistent change
across the five revisions; nor do github_253, ieee_rem_fmod_sign_fail and
mem_store_chain_reads. The full-suite times that suggested them carry no
per-phase times or machine load, so they cannot be attributed.

Follow-up issues: #1059 (solver warming and #1008), #1049 (bzip3)

# Do not fold high slices from range bounds

#2520 made an extract of bits above a term's unsigned bound fold to zero.
The fold is correct, but it made esbmc/github_1068 slower: the walk is
unchanged and the extra time is all in the final solve. Remove it and
keep the rest of that change.

Two Release builds of main 5fea9a754, with and without the fold, ran side
by side. Three runs of github_1068 took 6.15 to 6.19 s with it and 4.11
to 4.15 s without. A sample of 150 tests that take 2 to 20 s took 766.2 s
with it and 765.6 s without, a median ratio of 1.00, with no change of
verdict. Four of the tests that moved in that single pass were level when
repeated.

The probe in the 2026-12-23-range-arithmetic entry that folded 150,000
slices was the only gain recorded for the fold, and no test showed one.
The range query depth again serves only the assertions, so release
builds no longer count it.

Follow-up issues: none.

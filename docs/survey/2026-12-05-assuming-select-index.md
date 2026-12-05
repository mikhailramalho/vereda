# Fold a select's index under the path's facts

Recorded 2026-12-05. Adopted.

intel-tdx-module/tdh_sys_config__invalid_state_sys_state__cover_proof_havoc_memory
(unreach-call, expected false) answered in BenchExec before 2026-12-04 and
timed out after. Locally (6 cores, 2 per run, 300 s cap) the pre-rewrite
8c062ba8 answers in 86 s wall (walk 16.6 s at bound 65, solve 69 s), and
main (25febe36) times out: the walk at bound 65 takes 10 s, the Bitwuzla
solve never returns. Every earlier bound solves in under 0.4 s, and there is
one check.

Bisecting by the formula `--unwind 65 --dump-smt-only` prints (definitions
renumbered, lines sorted) found four changes in 94771510..25febe36:
#778 (9b923677), #792 (7900d663), #788 (02fb5b7a) and #800 (85b52027). The
solve takes 69 s before #778, 99 s from #778, and more than 290 s from #792
on (#788 and #800 change only a few terms).

#792 sent pointer `==` through `Encoder::assuming`. Here the program
compares pointers rebuilt from integers (`Memory::fromAddress` chains,
one arm per candidate object, each guarded by its allocation's success),
and the path knows those allocations succeeded. `Terms::assumed` folded the
chain wherever it met it except in a select's index: it walked a select
only to skip stores, never into the index. So `Memory::equal`'s
`select(bases, object(p))` kept the guarded chain while the offset and null
test used the folded one, and the formula carried both copies of six such
pointers, sharing nothing between them.

`assumed` now folds the index too, and rebuilds the select when only the
index changed. The formula at bound 65 has 22,012 lines (5.14 MB) where
main's has 22,307 (5.24 MB), and the solve takes 158 s instead of over 290 s;
on #792 itself the fix gives 157 s. Answers are unchanged:
`ctest -L vereda` and the 715 imported tests matching
`esbmc.*(ptr|pointer|malloc|array)` pass.

The rest of the gap to 99 s is not more work. With the fix, #792's formula
is smaller than the one before it (5.14 MB against 5.23 MB): the facts fold
the allocation guards out of the pointer chains, and 144 differences between
two objects' bases (`base#49 - base#40` and the like) that the earlier
formula built are gone. Bitwuzla takes longer on the smaller formula, as it
can when sharing changes (#741); the fix stops at removing the duplicate.
The task still needs about 170 s here, past BenchExec's 60 s, but
8c062ba8 itself needs 86 s on this machine.

# Argument strings as long as their contents (#863)

main's argument strings were objects of a fixed 4,096 bytes ending in a NUL
(2026-12-01-access-bounds.md), so a read past a short argument's NUL but below
4,096 bytes passed its bounds check. C17 5.1.2.2.1p2 makes each `argv[i]` a
string, whose object ends at its NUL. Each of the nine modelled entries now
points to an object of a nondet length of 1 to 4,096 bytes whose last byte is
0, as ESBMC backs `argv` (`clang_c_main.cpp`, `back_with_strings`: a static
`char[len]`, `1 <= len <= --argv-max-strlen`, 256 by default, and
`str[len - 1] == 0`; nothing is said of the bytes before it). The bound stays
4,096 rather than ESBMC's 256: a smaller one would hide paths where a program
reads a longer argument, and on 27_exStbFb below it saved only 12%.

envp, which was only a non-null pointer, is now modelled as ESBMC models it:
an array of `envc + 1` pointers for a nondet `envc >= 0`, null at `envc`, its
first nine entries below `envc` backed by strings as argv's are. envp[0] is
null for an empty environment.

The length is `last + 1` for a symbol `last` below 4,096 given to
`Terms::bound`, so the range of the size settles the check of a read at
offset 0 without the solver. The NUL is a constraint on the initial byte at
`last`, not a store: a store at a symbolic offset sits in front of every
later read of the shared arrays. Measured on 27_exStbFb (below), the store
version did not finish within 580 s where the constraint finished in 496 s,
on a loaded machine and not side by side. Reserving a bounded symbolic size's
greatest value in `Memory::allocate`, so that later objects can still defer
their layout, changed nothing measurable there and was dropped.

## Cost

Main machine, cores 60-69 under a load average near 30, so ratios between
runs started together are what count.

| test | main | this change | 256-byte bound |
| --- | ---: | ---: | ---: |
| esbmc-unix2/27_exStbFb, k = 8 solve | 164.6 s | 453.0 s | 399.8 s |
| esbmc-unix2/27_exStbFb, peak memory | 807 MB | 1,160 MB | 1,130 MB |
| esbmc-nonz3/01_cbmc_String_Abstraction6, wall | 1.6 s | 4.7 s | |

The cost is the one #677 met when it first tried string-sized objects:
every `strcmp`, `strlen` or `atoi` step through an argument leaves a bounds
check the solver has to prove, through the array, from the NUL at `last`.
27_exStbFb calls `strcmp` on `argv[i]` for a symbolic `i` in a loop, so each
step chooses among nine objects of symbolic size. With CI's 300 s test
timeout, 27_exStbFb would time out (counted as skipped) rather than fail.

SV-COMP ArgV (sv-benchmarks 55691fce, `c/ArgV.set`, 44 tasks, 63 runs over
unreach-call, valid-memsafety and no-overflow; 60 s, `--incremental-bmc`,
main and this change side by side, 8 at a time): every verdict is the same
(44 TRUE, 4 FALSE_REACH, 15 timeouts on both). Times match within noise but
for `antirez_redis_strl` under valid-memsafety, 16.7 s to 21.2 s,
`antirez_redis_strl_tract` under unreach-call, 2.2 s to 2.8 s, and
`natsteven_sorts_bub` under unreach-call, 0.8 s to 1.4 s.

## Imported tests

esbmc/github_10239_fail (argv) now reports the bounds violation at line 9
that ESBMC reports. Its other expectation, a passed null-pointer check, is
not met: the path fixes `argc` to 5, so the null checks of `argv[3]` and
`argv[4]` fold away and Vereda prints no line for them. esbmc/github_10382_fail
(envp) now fails its bounds check, but at line 0: InstCombine merges the
loads of `envp[1][256]` and `envp[0][0]` in the two branches into one load
in the return block, whose merged location has no line. Both stay FUTURE,
re-marked with what remains.

## Examples

The new tests in tests/vereda (`argv_string_bounds*`, `envp_string_bounds*`,
`envp_empty_fail`) agree with ESBMC, except `envp_string_bounds`, which
ESBMC fails: it backs only five entries, so `envp[5]` at `--unwind 6` is an
unbacked pointer. Under ASan and UBSan no example reports anything except
`envp_empty_fail`, run with an empty environment (a SEGV on null): neither
instruments the initial process stack, where the strings live.

Follow-up issues: #632 (argv and envp past their ninth entry); a bounds
check on a load InstCombine merged from two branches reports line 0; checks
that fold away print no passed line under `--multi-property`, where ESBMC
prints one.

# Loop tests spread over several blocks, before the incremental cut (#896)

Under incremental BMC, a loop whose exiting header has effects is cut after
the header at the bound: its exit paths and effects stay, and only the
in-loop continuation counts as unwinding (#397). `testedBody` looked only at
the header, so a compound test such as `while (counter++ < 10 && counter++ <
2)`, which clang splits into a header test, a block computing the right
operand and a second exiting branch, was cut before the right operand ran.
With one body completed and the second test failing, main answered UNKNOWN
at bound 1, where the loop has in fact exited.

`testedBody` now follows a straight chain of exiting tests from the header,
with unconditional blocks allowed between two tests, and returns the
in-loop successor of the last test. It stops at inner loops, cycles,
branches with two in-loop successors and, past the header, branches into a
block that ends in unreachable. Whether to cut later still uses the
existing rule (an effect, or a value feeding an in-loop phi, anywhere in
the chain), so pure tests keep their solver-query schedule. `region` now
cuts when it reaches that continuation, and the chain's blocks are walked
normally, calls, allocations, checks and exits included. Every other loop
block is reachable only through the continuation, so nothing else is cut
early. A deeper bound restores the state saved before the header, so a call
made while testing is not applied twice, and fixed `--unwind` is unchanged.
A first version required every block of the chain to be a conditional
branch; it missed clang's unconditional edge from the right operand's block
to its branch.

Ten `incremental_exit_chain_*` tests (volatile tests, effects only in later
operands, calls suspended and resumed across a checkpoint, calls that
allocate and free, and fixed-bound and short-circuit controls): sixteen of
their configurations were UNKNOWN on main and now give the expected verdict.
On the fermat, hardness and softmax tasks #896 names, verdicts are the same
and CPU totals 576 s on main against 572 s, over two runs each in opposite
orders. The own suite passes (2,465), and so do the imported loop, unwind
and short-circuit tests.

Still open under #896: test regions that branch (an `||` whose header has
two in-loop successors), self-loop headers, which need a frontier inside
the block, keeping easy SAT unwinding queries when pure tests advance, and
the uthash_SFH_test9-2 timing flag from a stored induction value.

## github_1353 follow-up

The longer frontier sends 25 checks (main: 6) to non-incremental solving
at bound 1. Joining its 22 safety formulas took 6.5 s for the NULL
dereference main finds immediately. ca843330 isolated every safety check,
but repeated expensive UNSAT proofs slowed 27_exStbFb. The revised rule
isolates a leading Boolean-literal violation, allowing preprocessing to fix
its symbol, then joins compound checks and narrows a SAT answer to the first
failure. Thus github_1353 still asks only for `!malloc_succeeds#0` first,
while compound checks can share their proof. No timing or count thresholds
select queries; unwinding and multi-property queries retain their strategy.

## Branches into unreachable

With that rule, 27_exStbFb still took 87.4 s of solving on the box, against
26.6 s on main 722d9833, and 1,463 MB against 889 MB. The PR's walker change
alone (main's solver) gave the same slowdown locally, 236 s against 70 s, so
the solver rule was not the cause. The chain followed the column loop of
`main` into its body: clang guards the `col % 2` there with a
division-overflow branch to a handler block that is only `unreachable`
(Vereda folds its condition to true), and since that block lies outside the
loop the branch looked like one more exiting test. The frontier moved past
the `RGB2YUV` call and the loads before it, so each bound walked a whole
body before the cut. Such a branch is a check inside the body, as are live
sanitizer traps, `__builtin_unreachable` and calls to exit, not a loop
test, so the chain now stops there; the header keeps main's rule. Locally,
github_1353 takes 0.2 s as on main with main's solver, so the solver
changes above (ca843330 and its revision) were only working around the
longer frontier and are dropped: non-incremental solving is main's again.
27_exStbFb then cuts every loop where main does and solves in 69 s (main
70 s, 820 MB against 838 MB, on the loaded machine).
github_1198 goes back to FUTURE (UNKNOWN at bound 2, as on main): it
reached its bug only because the chain crossed the `rand() % 100` handler
in a constant-bound inner loop, whose effect then let the pure header test
run at the bound.

On the box (`box/perf --tests --runs 3`, main b43dac5b against this branch
merged with it), every verdict is unchanged and nothing regresses: wall time
github_1353 0.06 → 0.05 s, 27_exStbFb 27.0 → 27.5 s (849 → 872 MB),
32_floppy 43.4 → 43.7 s and 33_s3_srvr_blast_04 71.7 → 72.3 s.

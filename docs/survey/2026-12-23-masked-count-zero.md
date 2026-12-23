# Shared count-zero masks

At 0481cbdfc, repeating `add i32 %v, %v` four times after a poison-on-zero
count succeeded with `--ub-count-zero-check` when the final select chose zero
on zero input. Five repetitions produced a spurious failure. Repeated edges
consume 63 worklist visits for six values, past the old budget of 32.

Track which cast and add users have already entered the worklist per intrinsic.
The input and masking condition are fixed for that traversal. All terminal
edges are still checked. This takes linear work in the visited uses, with
space proportional to distinct values.

I compared two Release builds on 40 IR cases using ctlz and cttz, 4, 5, 6,
32 or 256 doublings and four consumers. Both builds rejected all unmasked
uses and uses as divisors of unsigned division or remainder. The patched
build accepted all ten masked cases. The baseline accepted only the two
at depth four. The focused CTest selection passed 315 tests with 31 skips
after building and rerunning the encoder unit test.

Follow-up issues: none.

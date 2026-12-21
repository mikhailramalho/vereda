# Cancel conditional increments in a difference

In `difference_symbolic_false`, the first six iterations preserve the
difference between two unsigned counters. Each conditional update shares
the previous value between both arms. Subtracting the resulting choices
left Bitwuzla to rediscover the same modular identity at every bound.

`Terms::sub` now pairs choices with equal or complementary guards, cancels
common addends in either operand order and removes a choice only if both
arms leave the same ordered pair of operands. This preserves subtraction
modulo the bit width, including when only one side wraps. The walk memoizes
paired choices locally and examines at most 128 pairs. A budget cutoff leaves
the unexamined pair unchanged. No speculative solver terms are built.

## Measurements

Compared release binaries built from `c5bdd0a9f` and this change. Each row
runs main then the change on CPU 39, including the front end in wall time
and user instructions. Other builds and tests ran concurrently. Run once
per width with `./vereda.py --bin <binary> --clang <clang-23> -m32
--k-induction --max-k-step 16 tests/vereda/difference_symbolic_false.c`,
replacing `-m32` with `-m64` for the second row.

| Width | Verifier seconds | Wall seconds | User instructions, billions |
| --- | ---: | ---: | ---: |
| 32 | 51.341 → 0.149 | 52.26 → 0.30 | 133.839 → 0.696 |
| 64 | 55.097 → 0.162 | 55.30 → 0.32 | 133.840 → 0.696 |

All four runs failed `main.assertion.2` on line 26 with `count = 7`.
With `-m32 --dump-smt-only`, the bound-six base query went from 24
`ite` expressions to zero. At bound seven, one arm increments only one
counter. Both builds retained 28 choices in that query.

The safe controls used CPU 38, `-m64 --k-induction --max-k-step 31`.
Each remained SUCCESSFUL. Instructions help distinguish changes in work
from wall-time variation on the shared host.

| Case | Wall seconds | User instructions, billions |
| --- | ---: | ---: |
| difference_classes_safe | 6.22 → 6.81 | 13.883 → 13.884 |
| difference_conditional_classes_safe | 15.66 → 15.95 | 39.096 → 37.176 |
| difference_symbolic_safe | 2.32 → 2.17 | 6.011 → 5.516 |
| kinduction_nested_relational_safe | 21.94 → 20.49 | 60.342 → 60.343 |

For a mismatched case start with two nondeterministic unsigned integers.
Emit 256 consecutive copies of `if (__VERIFIER_nondet_uint()) { x += 1;
y += 2; } __VERIFIER_assert(x - y != i);` with literal indices 0 through
255. With `-m64 --unwind 1 --dump-smt-only` on CPU 39, two runs per build
in change/main/main/change order took 772.6–773.1 million instructions on
main and 777.5–778.2 million with the fold, about 0.66% extra. Wall times
were 0.33–0.34 s. This measures one adverse shape, without a solver search.

The speedup appears concentrated. I compared SMT query hashes for 359 local
SV-Benchmarks inputs in `loop*` and `bitvector-loops`, preferring preprocessed
files, using the unreach-call property and `-m32 --k-induction --max-k-step 6
--dump-smt-only`. There were 358 matches and one eight-second timeout
(`loops/n.c24.i`) on both builds. Of 17 local `*difference*.c` inputs with
those flags, only the two `difference_conditional_classes` queries changed.
The flags for this screen differ from the timed reproduction above.

Follow-up issues: none

# Keep the `disjoint` InstCombine puts on an `or`

Recorded 2026-12-10. Issue #1405, found in #1378 (pull request #1403).

## What was lost

InstCombine turns `a + b` into `a | b` when it shows the two share no one
bit, and marks the `or` `disjoint`. `stripUBAssumptions` ran after
InstCombine and cleared the mark with the other poison-generating flags.
SCEV reads an `or` as an addition only when it is marked, so the value
became opaque to it and a recurrence through it was lost.

It shows where an index has a second use. With one use InstCombine splits
`getelementptr [16 x i32], ptr @c, i64 0, i64 (i * 8 + j)` into two
getelementptrs and no `or` is made. With two it keeps the index, and since
`j < 8` in the loop, the sum becomes `(i << 3) | j`:

```c
for (size_t i = 0; i < 2; ++i)
  for (size_t j = 0; j < COLS; ++j) {
    size_t k = i * COLS + j;
    g += k;
    c[k] = 7;
  }
```

On main (f097650d) the store's address is no recurrence, the inner loop gets
no summary, and `--unwind 4` ends in an unwinding assertion. This is
`tests/vereda/summary_disjoint_index.c`, with a failing twin.

## What LangRef says

LLVM 23.1.6, `or`: "`disjoint` means that for each bit, that bit is zero in
at least one of the inputs. This allows the Or to be treated as an Add since
no carry can occur from any bit. If the disjoint keyword is present, the
result value of the `or` is a poison value if both inputs have a one in the
same bit position."

## The change, and why it is sound

`stripUBAssumptions` now clears `disjoint` only in its first call, on the
input. Every later call leaves it.

- The input's marks go as before. Optimised bitcode may carry a `disjoint`
  that rests on `nsw` or a range, which Vereda does not assume.
- After the first call no flag is left, clang's unoptimised output has no
  `disjoint`, and the models are built at `-O0`. So a mark seen later was
  set by Vereda's own InstCombine run, on IR without flags, from the bits
  it knows.
- The encoder ignores the mark: it encodes the `or`, as before. Where the
  operands share no bit the `or` and the addition are the same value, so
  what SCEV concludes from the addition holds for the term the walker
  builds.
- The passes run after InstCombine (bdce, scalarizer, loop-simplify, lcssa,
  inferattrs, mem2reg, function-attrs) fold no check with it.

The one case where the operands could share a bit is an operand that is
poison in LLVM's terms although no flag is left: a shift by the width or
more, say. InstCombine's proof assumes there is none. That trust is not
new: where InstCombine made the `or` out of an `add`, the walker already
encodes the `or` on the strength of the same proof.

Turning a marked `or` back into an `add` before stripping was the other
way. It needs the same proof, and gives the solver an adder where it had an
`or`; the term builder does not track known bits and would not fold it
back. Not adopted.

## Measured

A sweep of every `tests/vereda` test with the output kept (7,708 runs of the
binary; each test's RUN lines, 60 s limit), main against the change, before
the two new tests were added:

| | main | change |
| --- | --- | --- |
| "Summarised" lines | 337 | 337 |
| loops summarised | 381 | 381 |
| "Proved by k-induction" lines | 195 | 195 |
| SUCCESSFUL / FAILED / UNKNOWN | 1629 / 1901 / 230 | 1629 / 1901 / 230 |

The suite gains nothing: none of its tests has such an index. The new test
is the only one whose result changes (unwinding assertion before, one loop
summarised after, at `-m64` and `-m32`).

## #1403's `dropProvenIndexChecks`

#1403 adds a check call that uses the index, which gave the
`summary_matrix_product*` tests exactly this two-use shape, and it drops the
checks SCEV proves so that those tests keep their summaries. With #1403's
code applied here and that step disabled, all seven `summary_matrix_product*`
tests pass: the workaround is no longer needed for them. The step is still
worth keeping. Without it two proved checks stay in
`summary_matrix_product.c`'s loops, and under `valid-memsafety` a loop with
such a call is not summarised (that run ends in an unwinding assertion; the
same run with the step enabled was not made).

Follow-up issues: none.

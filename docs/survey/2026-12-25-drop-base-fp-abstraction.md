# No floating-point abstraction in the base case (#2660)

Under k-induction the base case first replaced floating-point products,
quotients and conversions by unknown functions, and asked the exact query
only once the abstract one had answered. On 16 `seq-mthreaded/rek*` tasks
the abstract query gave no answer in 60 s, while the exact one is easy.

## Cause

The first bound of `rekh_nxt.1.M1-1` has 787 abstract operations over four
functions. The solver must make equal arguments give equal results, and it
does so by adding a lemma for each broken pair it finds. After 50 s it had
added 401 of them and was still going. The arguments are floating-point
values, so each lemma brings more bit-level work.

## Cures tried

On four of the tasks none of these gave an answer in 60 s: a free value per
operation in place of the functions, abstracting only products and quotients
of two symbolic operands, and free values with a renewed solver before the
exact query, with and without that operand rule. With free values the
abstract query can end, but the exact query after it did not. Free values
also lose the equalities that `amount500_file-97` needs in its base.

## Decision

The base case now asks the exact query only. The replay of the abstract
model's inputs goes too, since only the abstract query fed it. The inductive
step keeps its abstraction, and its queries do not change.

| Tasks, 60 s | Main solves | Now solves |
| --- | ---: | ---: |
| 16 `rek*` tasks of the issue | 0 | 15 |
| 22 other floating-point tasks | 17 | 17 |

| Task | Main s | Now s |
| --- | ---: | ---: |
| `softmax_9_unsafe` | 11.9 | no answer |
| `hardness_operatoramount_amount500_file-125` | 34.7 | 53.1 |
| `hardness_operatoramount_amount500_file-97` | 19.1 | 39.5 |

`rekcba_aso.4.M1` stays open. `softmax_9_unsafe` is a known loss: the replayed
inputs found its failure, and the exact query has no answer in 165 s. The two
amount500 tasks are the ones the abstraction was made for.

A trial build that only switched the abstraction off ran 89 more
floating-point tasks. It solved 67 and main 66. It gained `rekh_nxt.3.M4` and
`rekh_nxt.1.M4-2`, and lost only `softmax_9_unsafe`, which is among the 89.

On `rekh_aso.2.M1-2` the search over boxes of inputs took about 40 s and
562,197 boxes on the abstract formula. On the exact one it stops after one box.

These are single runs. Small programs with the same kinds of operations ran 1.5
to 4 times faster than on main, but none left main without an answer while
the new code was quick, so there is no new regression test.

Follow-up issues: none

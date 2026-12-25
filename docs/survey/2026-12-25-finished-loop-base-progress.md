# Keep the base abreast of replayed loops

In run 51662789714 the eleven neural-network cases in #2729 finished
at base bound 31. The step had yielded to the base at bounds 3, 7, 15
and 31 as it retried inner cuts. In run 51737267461, #2692 correctly
retired loops whose every invocation the base had already discharged.
Exact replay of these loops in the step removed the retries. The base
stopped at 3 or 7 while induction worked on arbitrary states. On
`sll_2x20x20x1_case_5_safe` main f355d3d0b reached a step query with
84 inputs. The fully unwound base has only two inputs.

The first inductive walk already reports progress when it folds past
its bound. It now also reports back edges during exact replay of a
finished loop and its children. When replay gets ahead of a base with
finite cuts, the driver runs the next existing doubling bound, respecting
the stride and the last configured bound. The live base bound is shared
across visits, so a second replay of the same depth adds no turns.
A nonterminal base resumes the suspended walk without discharging any
step obligations. Neither the retirement condition nor the proof
checks change. Parallel workers, formula dumps and witness replay keep
their existing schedules.

## Measurements

I used the nightly wrapper flags for ILP32 incremental unreach-call
with k-induction. On GCC 15 Release, ten cases proved TRUE within 60 CPU
seconds, including the traced case in 0.97 s. The largest, 4x20 case 5,
reached the final base solve within that limit and proved TRUE in a
longer run at 66.94 CPU seconds. Clang 23 Release gave ten proofs in
0.78 to 32.38 CPU seconds. The last took 60.98 and 62.39 CPU seconds, so the
nightly budget can still be tight on that case. This run refuted
18,089 boxes, exactly as many as the earlier successful nightly. All
eleven proofs finished by complete unwinding at bound 31.

Both the bounded and unbounded
Triplicated cases from #2692 still proved at induction depth 3.

The regression program runs a finite setup call before a loop whose
fifteenth iteration can fail. With stride two, the base reaches that
failure during replay. With a maximum of 14 the last legal bound is
13 and the verdict stays UNKNOWN. Both cases passed at both widths.

Follow-up issues: none.

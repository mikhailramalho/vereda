# What would a predicate count prove?

Vereda 63472c774 timed out on both expected-true tasks in #2053.
I used SV-Benchmarks eb5dbd4c217, each task's YAML input, Clang 23,
ILP32, unreach-call, incremental BMC and k-induction. Each run had
60 seconds including compilation. The controls change the source to
isolate obligations. A success with an assumption says nothing about
whether that assumption holds in the original program.

## partial_mod_count_limited_base

The first induction step was inconclusive. Vereda then deferred further
steps while unwinding the finite base. At timeout it was still walking
the writer at bound 262143, below the first possible conditional overwrite.

I tried two independent edits. The writer edit adds
`__VERIFIER_assert(k < 2)` after the conditional increment on every
iteration. The reader edit adds `assume_abort_if_not(j >= 0 && j <= k)`
immediately before checking `j < 2`. This grants the reader a consequence
of counting the same predicate over a prefix and the whole array.

| Writer assertion | Reader assumption | Result |
| --- | --- | --- |
| Absent | Absent | Timeout |
| Present | Absent | Timeout |
| Absent | Present | Timeout |
| Present | Present | Successful at bound 1 in 0.30 s |

The separate writer assertion generated the candidate `0 <= k < 2`.
Replacing it with the equivalent assertion `k >= 0 && k < 2` for this
nonnegative count left only the weaker scalar range `0 <= k <= 1000000`
for k and timed out even with the reader assumption.

A useful implementation would propose scalar bounds from the guards
controlling the values stored and check them by induction. It would also
need a prefix inequality inside the reader. Equality of final modular
totals alone cannot justify it. Here each increment is at most one and
there are a million elements, so both counts fit signed int. In general
the proof must establish sufficient range before using monotonicity.
The writer stores an initial value and may overwrite it in the same
iteration. A growing prefix can count the final element once at the
back edge if all earlier elements are proved unchanged.

## relax-2-2

Both initialisation loops were summarised. The first induction step
was inconclusive and the base solver was at bound 127 at timeout.
I kept the length check and independently replaced each of the two
remaining assertion calls with `(void)0`.

| Additional checks retained | Result |
| --- | --- |
| Both | Timeout |
| Accepted prefix only | Timeout |
| Rejected prefix only | Timeout |
| Neither | Successful at bound 1 in 0.30 s |

The accepted path needs equality at shifted indices after the chosen
first mismatch. The rejected path must establish a second difference,
including the possible extra pattern element. The comparison index
depends on earlier mismatches. Even a count over a fixed reader sequence
would leave that dependence unresolved. Neither path writes the arrays
during comparison. A checked relation between scan positions and running
mismatch counts is a separate obligation from tracking writes.

Follow-up issues: #2053.

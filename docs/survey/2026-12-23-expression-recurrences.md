# Deriving a recurrence for a post-loop expression

The starting point was Wang and Lin's [CAV 2024 paper on polynomial expressions](https://doi.org/10.1007/978-3-031-65627-9_20).
An expression of changing registers can have a simpler recurrence than its
operands. This experiment takes the expression directly from an unreach-call
property and tries a constant difference at the machine width. It does not
enumerate a polynomial basis or assume mathematical integer arithmetic.

For example, consider unsigned words with simultaneous updates

```
x' = u
y' = y + (x - u) * (x + u) + 1
```

For any new input u, the expression x*x + y advances by one, including
on wraparound. A post-loop check of the final value suggests the invariant
x*x + y == 16 + i when x, y and i start at 3, 7 and 0.

## Proposal and proof

The existing second round of post-loop proposals examines each arithmetic
side of a comparison once. The new producer takes same-width sums, differences
and products of constants and registers from a single header. It needs a
nonconstant product and constant entry values. It shares the existing
per-header limit as a separate proposal category.

The producer computes the initial value and samples the difference at zero,
with simultaneous updates. It picks one arm at merges and uses zero for
unknown inputs. A nonzero difference requires a unit ascending or descending
counter at that width. A zero difference proposes a constant. The sampled
update can be wrong. The normal candidate checks validate the detached
equality on entry and for preservation across the actual loop, including
other choices. A refuted proposal contributes no assumption to the proof.

Inside an inductive step with such a proposal and abstract products, the
term builder distributes one layer of a product of sums or differences.
This exposes the same monomials in a factored update and in the checked
expression before multiplication is abstracted. One application creates
at most four products. Distribution is disabled within that rewrite and
does not change the base queries.

## Scope and costs

The unrestricted prototype introduced redundant nonlinear terms when
registers already followed additive recurrences. On cohencu-ll_fixed it
hit a 30 s measurement limit where main finished in 11 s. Restricting
proposals to dataflow from calls or loads lost both a geometric update
(x' = 13*x + 9) and a conditional choice between x+9 and x-5.

The final version asks ScalarEvolution lazily, once per function. When
every component has an AddRec for the same loop it skips the product
proposal. This targets cases where the component analysis leaves a gap,
including both of those controls and fresh values from calls and loads.
It can miss a useful relation among already understood registers. In a
paired rerun cohencu-ll_fixed took 7.78 s on main and 6.22 s here, both
UNKNOWN at k=1. Timing varied under load. The relevant result is that
the additional product query is gone.

## Local comparison

Release builds at d17259f44 and with this change used LLVM 23 and Bitwuzla,
incremental BMC and k-induction for unreach-call, capped at k=1 for the
comparison. No measurement limits were added to Vereda.

* At both -m32 and -m64, main returned UNKNOWN on the 100000-step square,
  cross-product and geometric tests. All six runs now prove the property at
  k=1. The two-input cross-product case took about a second to prove.
* For a differential check I used four iterations, masked fresh operands to
  four bits, and compared square and cross-product updates, increments
  0, 7 and -3, both counter directions, both target widths, and a mutant
  that can add one more at i=2. Unrolling to six on main verified all
  24 safe variants and found all 24 violations. At k=1 main returned
  UNKNOWN on all 48. The change proved all 24 safe cases and returned
  UNKNOWN on all 24 mutants. A separate regression allows the base to
  reach the bug and checks for FAILED. A masked conditional square update
  remained inconclusive in an exploratory run.
* With an external 8 s limit per run, 154 unreach-call tasks from
  nla-digbench, loop-invariants, loop-invariants64, loop-lit,
  loops-crafted-1 and loop-zilu had identical outcomes. A further 63
  tasks selected by a multiplication near an assertion or branch from
  bitvector-loops, loop-acceleration, loop-crafted, loop-industry-pattern,
  loop-invgen, loop-new, loop-simple and loops also matched. Together
  there were 119 successes, 9 violations, 78 inconclusive runs and 11
  timeouts per build. Only egcd-ll.c emitted a new proposal, which failed
  preservation. There is no measured verdict gain on these 217 tasks.

Follow-up issues: none

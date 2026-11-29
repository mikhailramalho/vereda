# Normal forms, memory joins and solver shape

PR #536 originally normalized every commutative sum, product, mask and
comparison into a fixed operand order. It also rewrote subtraction as addition
of a product by -1. This helped #535's differently grouped accumulator
expressions fold, but regressed `esbmc/32_floppy`.

There were two distinct effects. `Terms::arithmetic` classified the new
negation and shift representations as expensive multiplication/division.
`Memory::ite` uses that classification to flush an object's known bytes into
arrays, so the change altered the memory encoding as well as arithmetic syntax.
Also, rewriting every expression changed the formulas and search state seen by
Bitwuzla's walk-time queries and final solve. Equivalent expressions need not
give its rewriting, bit-blasting and SAT search the same work.

Commit 4ced5e09 repaired the classification and emitted linear forms with Sub
nodes, but did not fix the slowdown in these measurements. Commit 273f4c41
separates equality recognition from solver representation: canonical keys intern
equal expressions while retaining the first expression's shape, except where
operands can be eliminated. Products still normalize their factors. This keeps
the sharing benefit without routinely redrawing the solver's formula.

## Measurements before merging main

The fixture is the imported 64-bit `tests/esbmc/32_floppy.c`, compiled once with
the front end and clang 23.1.6. Direct binary runs use that same saved IR with:

```
--unwind 1 --ub-pointer-check=false --ub-div-by-zero-check=false --error-label ERROR
```

Builds use RelWithDebInfo, LLVM 23.1.6, camada 0.26 and mimalloc 3.7.0. Each
version ran three times, sequentially per version, pinned to one logical CPU,
with versions on separate CPUs and a 180-second limit. Binaries were frozen
before these comparisons, and their hashes recorded. Every completed run reports
the same assertion failure with four checks and 300 symbols.

| Version | Median walk s | Median solve s | Median wall s | Median peak MB |
| --- | ---: | ---: | ---: | ---: |
| Original PR base e3552c0a | 50.742 | 16.833 | 69.77 | 986 |
| Original normalization d41c6186 | 44.454 | 63.519 | 110.31 | 1569 |
| Initial repair 4ced5e09 | 35.632 | 86.660 | 124.82 | 1597 |
| First-shape keys 273f4c41 | 44.391 | 22.496 | 68.67 | 1111 |

The wall numbers include process startup and error-trace construction. They
are local measurements, not the absolute times from the CI runner. In the
first-shape commit's published CI performance job, the original regression is
no longer reported and the job passes.

## Additional fixes and regression coverage

The review adds two small compatibility fixes. Constant logical right shifts
are UDiv nodes internally; range analysis now recognizes a power-of-two divisor
and applies the original shift range rule, preserving its stride and path-local
bounds. This allows comparisons such as a zero-extended byte shifted right by
two being at most 63 to fold again.

A constant times a sum must also keep its constant last even when preserving
the factored shape. Previously `4 * (x + y)` could retain a constant-first Mul
node, missing shift lowering, arithmetic classification and exact division
cancellation. Its original expression remains factored, with the folded
constant placed last. The regression test fails without this repair.

Tests also cover preserving the first sum grouping, comparison operand order
and conditional orientation while sharing equivalent expressions; cheap
negations/shifts whose children may still contain expensive arithmetic;
subtraction lowering and solver-checked equality at widths 1, 8, 32 and 64;
the minimum signed coefficient; and the original signed-accumulator example.

The merge with main 3c0a6468 retains #539's contextual comparison pushing and
conditional-arm simplification before first-shape interning, and registers
both unit-test executables. That merge exposed another performance interaction:
main took a median 49.95 seconds overall, but the merged normalization branch
took 93.89 seconds (50.082 seconds walking, 41.728 solving, 1405 MB).

The remaining rewrite happened even with first-shape keys: combining literal
constants counted as dropping operands, so `(u + 1) + v + 2` could still be
rewritten to `(u + v) + 3`. The key should combine those constants; it need not
reassociate the expression sent to the solver. A targeted variant preserving
compound sums restored a 35.695-second walk and 8.903-second solve.

The adopted rule counts nonconstant summands separately. A compound sum retains
its first shape when only its literal constants combine; symbolic cancellations
and coefficient merging can still rebuild a smaller expression, as can a whole
sum collapsing to a monomial or constant. Keys still share the two differently
grouped sums. A regression checks that the first solver shape is preserved while
an address minus its base still collapses to a compact offset. This keeps the
arithmetic-sharing benefit and the existing pointer-recovery simplifications.

The final production build was measured three more times against a separate
RelWithDebInfo build of main 3c0a6468, with the same saved IR and flags:

| Version | Median walk s | Median solve s | Median wall s | Median peak MB |
| --- | ---: | ---: | ---: | ---: |
| Main 3c0a6468 | 39.128 | 10.452 | 51.86 | 924 |
| Merged PR with the review fixes | 38.484 | 10.288 | 51.06 | 906 |

The assertion still fails as expected. The full three-run ranges are
37.407–39.163 seconds walking and 9.809–10.488 solving for the fixed PR,
against 38.223–39.612 and 10.022–10.641 for main. These controls show the
regression is removed on this fixture, rather than relying on the older main
or a diagnostic build whose instrumentation changed solver behavior.

## Validation

The final merged build passes the full 7,481-configuration suite: 3,856 passed,
3,625 skipped, no failures (282.18 seconds with eight workers). The targeted
normal-form, contextual-simplification and address-recovery unit tests also
pass. The new shape assertions were observed failing before their respective
fixes, including the constant-first product and constant-only sum reassociation.
The tests retain the signed-accumulator identity and prove representative
subtractions and minimum-signed-coefficient cases with Bitwuzla.

## Experiments not adopted

Restoring old subtraction, disabling constant-shift normalization, disabling
distribution, and preserving only the compact subtraction at the solver boundary
gave inconsistent or incomplete improvements. In particular, a 13-second solve
in an instrumented variant did not survive clean-build repetition; it is not
evidence of a production fix. The alternative that kept compact solver
subtractions and repaired arithmetic classification still took a median
105.20 seconds overall and 1596 MB.

Disabling Bitwuzla's own arithmetic-normalization pass did not repair the
4ced5e09 regression (85.16 seconds solving). Treating every constant multiply
as cheap also left an 81.70-second solve. Neither global policy change was
adopted. Restoring shift-range facts alone did not repair that older regression;
it is a separate precision fix.

After merging #539, removing comparison/conditional sharing or treating all
constant products as cheap still took about 93 seconds overall. A products-only
variant restored a 33.928-second walk and 8.681-second solve, but removed sum
normalization; preserving compound constant grouping achieves the same purpose
without dropping that feature. Keeping every compound sum unchanged also
worked on this fixture, but loses useful base cancellations, so the narrower
rule above was preferred.

Follow-up issues: #537 records the range-analysis gap addressed here and the
earlier subtraction-range loss repaired by first-shape preservation.

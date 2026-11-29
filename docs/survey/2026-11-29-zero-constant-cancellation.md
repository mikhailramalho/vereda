# Remove cancelled constants from compound sums

Review of PR #536 found that its first-shape preservation test retained
cancelled constants when multiple nonconstant summands remained. In particular,
`(a + 3) + (b - 3)` could retain those operations even though its canonical key
was the plain sum `a + b`. The terms were equivalent, but the representation
was inconsistent with rebuilding a sum when an operand disappears.

The preservation test is now:

```cpp
merged.size() == symbolic && (!k.isZero() || raw == symbolic)
```

A nonzero combined constant retains the first shape when no symbolic summands
merge. A zero combined constant retains it only if there were no literal
constant summands to remove. This also subsumes the old unchanged-operand-count
test. Canonical keys and bitvector arithmetic are unchanged; only the choice of
equivalent emitted shape changes. The comments above `shaped` and `linear` now
distinguish constant combination from cancellation and coefficient merging.

The regression constructs `(a + 3) + (b - 3)` with fresh symbols and asserts
that its emitted solver expression is the plain sum, then checks reference
sharing. The emitted-shape assertion failed before the fix. Reference equality
alone would not expose the problem: the first-shape cache can map a later plain
sum back to the original redundant expression. The nested `((a + b) + 3) - 3`
case is also covered.

The rebuilt normal-form, contextual-simplification and address-recovery unit
tests pass. The full 7,481-configuration suite also passes: 3,856 passed,
3,625 skipped, no failures.

## Canary measurement

Three pinned runs per version on the same saved 64-bit IR, LLVM 23.1.6,
camada 0.26 and RelWithDebInfo build settings compare the previous #536
head f0c7ac40 with this adjustment. The command uses `--unwind 1
--ub-pointer-check=false --ub-div-by-zero-check=false --error-label ERROR`.
Both versions report the expected assertion failure.

| Version | Median walk s | Median solve s | Median wall s | Median peak MB |
| --- | ---: | ---: | ---: | ---: |
| Before this adjustment | 39.554 | 10.755 | 52.66 | 922 |
| After this adjustment | 40.055 | 10.981 | 53.49 | 923 |

The observed wall difference is 0.83 seconds (1.6%) in this small sample;
these runs do not establish a performance improvement. They do not include
#541 and cannot establish how the combined changes perform.

## Measurement scope and follow-up

The previous survey's three-run 52 s → 94 s → 51 s comparison uses main
3c0a6468 and does **not** include #541. As of this review, #541 remains open.
Its reported independent solver regression must be checked again on the
combined tree once it lands; isolated timings do not establish the combined
performance. The requested rerun is tracked in #543.

Follow-up issues: #543.

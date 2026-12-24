# Proving scaled polynomial equalities

The unreach-call results of nightly run 51510907550 include 30 timeouts
on the 58 geometric-series tasks in nla-digbench-scaling. A single proof
pattern accounts for all 30. This count uses the Vereda results before
intersecting with any other tool's successes.

For example, take the residual `p = x*z - x - y + 1`. With updates
`x' = x*z + 1` and `y' = y*z`, expanding the next residual gives `z*p`.
The induction premise includes `p == 0`. The abstract multiplication in the
step need not distribute, so the solver can miss this consequence. Later
base cases then bit-blast wide products.

## Proof rule

The pointwise polynomial normalizer now also supports multiple atoms for
integer equality checks. Coefficients stay at the original bit width.
Products merge sorted lists of atom identities, retaining multiplicity.
An equality holds if its residual normalizes to zero. With abstract
products it also holds if the entire residual, up to sign, is a monomial
times a known zero residual. The rule never cancels a factor. Multiplying
by zero or by an even number can lose information modulo a power of two.

At a join, a fact from one arm must follow from the complete guard.
A choice of values is represented as `q + c*(p-q)`, with the condition
interpreted as zero or one. A sign-extended sum can be lifted through the
extension only if a guard fact excludes signed overflow at the original
width. Otherwise the extension remains an independent atom. Unsupported
terms, failed proofs and the existing polynomial expansion limits all
leave the original comparison available to the normal solver path.

## Reproduction

Build c71ff8d3f and this change in Release mode with LLVM 23.1.6 and
Bitwuzla 0.11.1. For each binary use the 58 inputs selected by the
nightly for this property. In `$SV/c/nla-digbench-scaling`, these are
`{geo1-ll,geo2-ll,geo3-ll,geo1-u}_*.c` and
`{geo1-ll2,geo2-ll2}_unwindbound1.c` (Bash expansion). Use a fresh
directory per run and absolute paths. The local 15 s timeout applies
only to measurement.

```sh
timeout -k 2 15 "$SRC/vereda-wrapper.py" --bin "$BIN" --clang "$CLANG" \
  --incremental-bmc --k-induction -m32 \
  --property-file "$SV/c/properties/unreach-call.prp" "$INPUT"
```

| 58 inputs | Base | Change |
| --- | ---: | ---: |
| Correct TRUE | 11 | 44 |
| Correct FALSE | 14 | 14 |
| Timeout | 33 | 0 |

Three of the local timeouts already passed in the nightly. Of the 30
nightly timeouts, the change proved 25 by induction and five by complete
unwinding. Their median reported Vereda time was 0.028 s, maximum 0.231 s.
All 58 runs produced a witness file. Witnesses were not independently
validated. In a separate base run, all 12 combinations of geo1-ll,
geo2-ll and geo3-ll with unwindbound1, unwindbound5, unwindbound100 and
valuebound50 still exceeded 60 s.

As controls I compared the same command on
`{bresenham-ll,cohencu-ll,cohendiv-ll,dijkstra-u}_{unwindbound2,unwindbound5,valuebound1}.c`.
All 12 verdicts matched across builds. The first pass allowed 12 s, with
three inputs rerun at 40 s after at least one build timed out. On those
three, base versus change wall times were 28.64 vs 27.43 s (bresenham),
8.52 vs 8.02 s (cohencu) and 9.32 vs 8.61 s (cohendiv). Single-run
control timings do not establish a speedup.

## Following products through the expression DAG

The first implementation looked only for a product at a comparison root
or one addition or subtraction below it. This loses both arithmetic and
control-flow equivalents. The revised product query walks the ring
expression through sums, differences, products, constant left shifts
and both value arms of a choice. It memoizes positive and negative
answers on immutable nodes, independently of path facts. The query,
coefficient collection, written-arm projection and pointwise array
rewrite now share one iterative postorder traversal. The existing
degree and term limits on polynomial expansion are unchanged.

LLVM also turns equality of two left shifts into a zero test on a
masked XOR. Comparing the low k bits of x and y is equivalent to
checking that `2^(w-k) * (x-y)` vanishes at width w. Apply this scale
to the coefficients of both goals and premises according to their
respective widths. A truncated equality cannot prove equality of
discarded bits. An extract starting above bit zero stays opaque.

### Three-way comparison

I repeated the 58-input experiment above on main c5f9599e9, the first
PR revision f5f16597a and this revision. Each PR build solved 44 safe
cases and found all 14 violations. Main solved 11 safe cases and all
14 violations, with 33 timeouts. The median reported time on the 44
safe cases was 26 ms on the first revision and 19.5 ms on this one.
Both PR runs emitted 58 witness files. All three builds agreed on the
12 nonlinear controls above when rerun with a local 50 s limit.

For four additional 32-bit unsigned probes, I used the same wrapper
with `--max-k-step 3` and a 10 s local measurement limit. Each loop
updates `x = x*z + 1` and scales the other summands by the fresh input z.
The comparison relates a running sum to the expressions below. The mixed,
choice and low-bit probes are in `kinduction_scaled_polynomial.c`.
The nested probe uses `x*y+a+b+c` and `sum = sum*z+y`.

| Compared expression | Main | First PR | Revision |
| --- | --- | --- | --- |
| Three nested additions | Timeout | TRUE | TRUE |
| Choice with loop-invariant selector | Timeout | Timeout | TRUE |
| Left shift and two independent additions | Timeout | Timeout | TRUE |
| Equality after both sides shift left by three bits | Timeout | Timeout | TRUE |

All four new proofs finished by induction at bound 1. Adding one to
the running sum update gave FALSE on all four probes on all builds.

I ran the first test command of each unrelated fixture with tests/run.py
on all three binaries side by side. Wall times in seconds are single
observations under load. The verdicts agreed in every row.

| Test | Main | First PR | Revision |
| --- | ---: | ---: | ---: |
| esbmc/32_floppy | 42.73 | 41.37 | 41.53 |
| esbmc-unix2/27_exStbFb | 1.27 | 1.27 | 1.12 |
| esbmc/github_939 | 3.63 | 3.28 | 3.63 |
| vereda/return_address | 6.34 | 6.09 | 6.80 |

Follow-up issues: none

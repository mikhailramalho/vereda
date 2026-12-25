# One iteration domain for loop checks and induction

This integration supersedes the experiments in #2751 and #2755. The
[exit census](2026-12-25-off-header-exits.md) for #2752 and the
[dense prefix measurements](2026-12-25-dense-induction-prefix.md)
describe the inputs and original baselines. In particular, a finite
scalar summary can now give a witness where the
[previous visit proof](2026-12-25-guarded-visits.md) required replay.

## Where the state comes from

A summary carries an iteration domain. The number of complete visits is
an exact exit count or a proposed period. In a nest, a coordinate map
also supplies the visit on each axis and each memory stream's footprint.
The partial final visit at a non-header exit executes the original
control flow with the state after the complete visits.

Both induction and complete summaries ask Loops::evolution for a scalar
value at the header. A completed inner loop can supply an update that
ScalarEvolution did not recognize directly. The correction belongs to
the loop, independent of whether every effect can be summarized.

The ordinary encoder checks proposed updates. The polynomial normalizer
can compare their low bits in the result ring, since truncation commutes
with modular addition, subtraction and multiplication. This does not
justify discarding high slices or extending across a narrower wrap.
After cancelling common powers of two in a binomial coefficient, the
reduced product only needs enough extra bits for the remaining division.

## Partial facts

The induction step can retain a projection even when fresh inputs or
memory effects rule out a complete summary. Require the proposed initial
values to agree with every entry. Bind the selected registers at the
same arbitrary modular index and leave the other registers arbitrary.
Re-encode the required total integer SSA operations, with no old loop
bindings. Every projected update has to agree with the next index,
including at wrap. If any of these checks fail, keep the original
arbitrary header.

For memory, resolve each callee access through the actual arguments at
its call site. Check the resulting streams together for span, aliasing,
alignment and dependencies. The original walk evaluates the body, so
two calls of a helper can use distinct data. Keep guarded, proven read
relations on the header snapshot. Only retain a relation if substituting
a fresh coordinate agrees with rebuilding the obligation after all
projections. A later observation instantiates the old formula, even
if the live array has since changed.

## Checks and witnesses

Probe a representative visit with private trace and claims. Establish
the entry and guarded successors, checking closure separately for a
period. An assumption, abort or undefined operation must not make a
later check appear reachable. Two symbolic visits of the same execution
check for competing failures. A model can suggest a blocking visit but
a universal check must certify that the proposed blockers suffice.

A deterministic visit has no input waypoint to replay. Its internal
branch decisions refer to the symbolic visit and would misdescribe
the first visit. Emit the concrete prefix and the target instead. A
target inside the loop can be certified without certifying a suffix
after a possible earlier stop. Keep the replay requirement for such a
suffix and for unproved joint input ranges.

## Measurements

Release build based on 66212dc00, LLVM 23, incremental BMC, ILP32 and
LP64 unless stated otherwise. Wall limits below are measurement limits.

* All four #2752 examples failed as expected at bound one with a target
  waypoint. Native replay with undefined-behavior checks reached the
  reported source line in all ten runs of the competing, seeded and
  relative periodic tests, the competing finite test and the partial
  exit test. Enumeration of two 8-bit counters agreed on all 64 runs
  (52 safe, 12 unsafe).
* The polynomial complement case that timed out on #2755 now proves
  by a complete summary in about 12 ms. Altering the identity gives a
  violation in about 15 ms. The original induction test still exercises
  the path with summaries disabled.
* With an unrelated fresh register in the loop, the projected-state
  control went from UNKNOWN at bound one to a proof. Allowing that
  register to alter the update exposes a counterexample.
* Both OpenBSD memset tasks proved at bound one in 23–27 ms. The dense
  add, diff, init, copy and partial copy examples also proved at bound
  one. Partial copy took 3.4–4.4 seconds and still costs more than
  main's later proof on ILP32.
* The memory change compared against the combined reference branches
  on 20 multidimensional tasks at 12 seconds and 60 standard ground
  reachability tasks at six seconds each, ILP32 via the wrapper. Seven
  multidimensional proofs were unchanged. The second group improved
  from 34 to 35 proofs with the same 19 violations. The gain was
  standard_compareModified_ground. On the integrated build both widths
  prove it at bound one in 0.33–0.41 seconds of verifier time.

The full Release build completed. The selected CTest inventory covered
3,169 runs across the induction, loop, array, polynomial, witness and
multiple-property suites. 2,892 passed and 277 marked FUTURE skipped.
No CORE test skipped and no test failed.

## Limits

The domain needs a proved count and suitable exit, or a closed period.
Period checking declines fresh inputs and mutable memory. Unresolved
earlier stops, unsupported scalar updates, non-affine helper addresses,
recursive calls and unproved memory dependencies keep the ordinary
walk or arbitrary header. A projected fact cannot discharge a base
case or stand in for a concrete counterexample.

Follow-up issues: #1736

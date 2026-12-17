# Checked comparisons across register widths

An intermittent check can skip the iteration that would exclude an
unreachable register combination. The retry after an inconclusive step
now tries equality for comparisons over two differently sized header
PHIs. The existing expression evaluator can replay a constant shift,
mask, truncation or extension directly from an arrival. This preserves
the IR's bit positions and signedness without introducing an independent
encoding of the same operations.

Each enclosing branch whose condition depends only on header state and
constants can supply a separate conditional claim. The guard is evaluated
again on each arrival, including the back edge. Dominance selects the
polarity to try. It gives no evidence of validity. The ordinary initiation
and preservation checks can reject any of these claims. To bound retry
cost the generator limits expression depth to eight, the expression walk
to small DAGs and proposals to 32 per loop.

## Measurements

I built main at 1ae21e21 and the change in Release mode with LLVM 23.
I used LP64, unreach-call, incremental BMC and k-induction at bound one.
All three safe tests below gave UNKNOWN on main and proved at bound one
with the change. Each uses a nondeterministic enable for the property
check and can hold its state for an arbitrary number of iterations.

| Test in tests/vereda | Required when |
| --- | --- |
| induction_register_slice | valid is set, byte equals bits 9 through 16 of word |
| induction_register_sign | valid is set, word equals the sign-extended byte |
| induction_register_zero | invalid is clear, word equals the zero-extended byte |

In induction_register_slice_false, the byte is one greater than the
slice on a valid update. The guarded proposal failed preservation and
the base case found the error at bound two.

I repeated the seven mixed-width cases from the [hardware survey](2026-12-12-hardware-step-inconclusive.md)
with a 25 second wall limit per run including compilation. Neither
revision proved any. Cambridge and Needham gave UNKNOWN on both.
On main all five CAL runs reached the limit during affine analysis.
With the change cal136 and cal137 returned UNKNOWN and cal97, cal122
and cal80 reached the limit during affine analysis. The machine also
ran builds during this sample, so the timeout differences give no
speed comparison. The completed hardware runs logged no new register
comparisons. This producer relies on a comparison in the prepared IR.

Follow-up issues: #2039 (derive field relations from register updates).

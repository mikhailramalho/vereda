# Entry guards for scalar loop rankings

Part of #1056. The prefix-free ranking path discarded branch facts when a
function had several loops. A second flat loop could therefore lose a fact
such as `step >= 1`, even when every entry passes that guard.

For flat loops in total integer functions, the transition now retains genuine
dominating branch edges outside every loop. Their conditions use the same
fresh external SSA roots as the loop, including preceding-loop exit PHIs.
The conditions constrain only the transition guard, never global solver state.
The existing exact rank checks still require strict nonwrapping descent.

Eight 32/64-bit configurations change from UNKNOWN to TRUE, covering exit
PHIs, swapped and inverted comparisons and fresh guarded inputs. Eight
zero-step, overwritten-guard, reconvergent and wrapping controls stay UNKNOWN.
Direct IR tests reject undef, poison and unsupported guard dependencies;
existing repeated-entry and nested-loop controls also pass. Native controls
pass at both widths, with address/undefined sanitizers at 64 bits.

Validation: 61 focused cases, 3,718 own tests and 84 active imported loop
cases pass. Five existing own tests remain skipped.

The five tasks named in the issue already pass on current main; they are not
new gains. This change does not infer general inductive supporting invariants,
use nested-loop entry facts or extend the proof to memory. Those broader
cases remain tracked in #1056. No performance gain is claimed.

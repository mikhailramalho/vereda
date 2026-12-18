# Single-thread barrier blocking and mutex result branches

The second review of #2135 found that the sequential barrier wrapper hid a valid blocked execution from termination: it assumed the barrier count was one and discarded a count-two wait. The wrapper now emits an internal blocking marker when the stored count exceeds one, before retaining the same count-one assumption. For termination the walker turns that marker into a nontermination claim. For other properties the marker has no effect, so the existing reachability path cutoff remains. The threaded SC barrier branch is unchanged.

The marker also makes a barrier-only program count as using synchronization, without making it count as having threads. This prevents structural termination ranking from proving completion before the blocking check is walked. It works both with and without mutex calls in the program. The count-one/count-two regression pair covers those two cases at both widths.

A barrier needs the configured number of arrivals to release a generation. Unlike condition waits, barriers have no permitted spurious completion that changes this conclusion. A single thread at a valid count-greater-than-one barrier can never supply the remaining arrivals. The blocked execution violates the same universal eventual-end termination reading used for the untimed condition wait in the preceding survey. Count one releases immediately and remains terminating.

The CFG ownership certificate already derives a fixed return value for every admitted lock, trylock and unlock. It now folds a direct integer comparison of those certified results at a conditional branch and propagates ownership only to the feasible successor. Both operand orders and integer comparison predicates use LLVM's APInt comparison. This small refinement fixes the balanced loop: a successful trylock always takes the matching unlock edge, instead of also propagating a fictitious held state from its failure edge. It does not infer ownership from an arbitrary zero return or weaken any admission check; only return values already proved by the ownership transfer are constants. Unresolved comparisons still propagate both edges.

The balanced-loop regression runs termination and default checks at both widths. Native sanitizer validation exercises both its nondeterministic lock branches. The barrier pair is compiled and run natively at both widths, with mutex calls enabled and disabled. The native CI helper includes the new single-thread barrier tests.

Reachability after the count-two barrier is still cut off, while termination changes from the old wrong TRUE to FALSE. No performance-based decision changes a verdict.

Follow-up issues: none

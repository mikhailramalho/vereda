# Let the base catch up during a folded induction walk

A bounded inner loop can continue beyond the induction depth when its
guard folds. The first step may therefore spend most of a run in an
arbitrary state before the retry callback gets a turn. Let the reachable
base advance once if this expansion reaches the next scheduled base
bound. Use the existing doubling progression, including the configured
stride and final bound. Later retries keep their ordinary progression.

The callback runs synchronously, with the step still on the stack. An
open base returns to the same iteration with its guards, checks and
solver intact. A terminal base result unwinds the step and discards it.
No step evidence is used as a counterexample. Parallel workers, formula
dumps and witness replay receive no callback. The reported step walk
time includes any base work nested inside it.

Counting terms instead also reached the next bound on the driver below,
but even small steps can build more terms than their reachable prefixes.
That version preempted ordinary induction diagnostics on several tests.
Elapsed time would make the order depend on the run. The folding point
uses information the verifier already has. It gives no preemption during
a solver query or straight-line code.

## Measurements

Compared with 7dff0608c under serial incremental induction, the 64-bit
LDV consumption ni_660x unreach-call task started base bound 3 during
the first step. Previously it stopped making base progress after bound 1.
Both timed out at 60 seconds.

On the 32-bit first-walk pair with stride two, both versions found the
failure at bound 3. It now precedes completion of the first step. The
safe case still proved at induction depth 1 after resuming from an open
base at 3. The conditional counter pair kept its proof at depth 1 and
failure at base bound 2 without an extra yield.

The 32-bit softsign w32 r1 case 0 controls kept the retry sequence 3, 7,
15, 31, 63. Both versions proved the safe case and found the failure in
the unsafe case at 63.

Follow-up issues: none

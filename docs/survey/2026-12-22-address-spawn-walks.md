# Shared address expressions and spawn reachability

The baseline is 98d570955, built in Release mode with LLVM 23.1.6.
Each pair used the same input, models and compiler.

In a function with an argv pointer converted to i64, chain 5,000 constant
additions and compare each result to a constant. For a second input, instead
convert each sum back to a pointer and compare it to argv. The unused
comparisons exercise address preservation before dead code elimination.
Median IR preparation over three pairs fell from 1.055 to 0.029 seconds
and from 1.752 to 0.046 seconds respectively. Both dumps matched.
Only PHI-free walks with one source populate the cache. Lifetime queries
still check both paths through every candidate freeing call.

A direct sequentializeThreads harness stored a constant to a global
10,000 times before 500 calls to pthread_create in one block. Five paired
runs gave a median of 55.2 versus 4.46 ms for the pass alone. IR matched
on this input and on a loop with a load and store before the spawn in the
same block. The backedge makes that earlier load subject to interference.
These synthetic probes isolate analysis cost. Whole-program gains depend
on the workload.

Follow-up issues: none

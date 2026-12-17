# Frame roots at arbitrary loop headers (#1721)

On main `1ee3c4ce3`, a helper returning inside a loop can appear to lose an allocation that its caller still holds. The step passed empty register and stack root lists to every tracking query. The same loss occurs when the loop runs in the helper and a suspended caller holds a pointer in a stack slot.

The step now collects roots at the same suspension points as the base. At a return it excludes the departing frame and includes the returned value. Each checked exit still has its own guarded graph. Graph construction failure or ambiguous recursive bindings make the step unavailable. Assumed iterations still impose no tracking hypothesis.

The lifetime audit excludes changes to the scope of carried stack objects, so their scope guards remain valid. The graph reads pointer slots from the memory state at the check. A register definition must dominate the suspension, precede it and still be in its defining loop if it has one. These restrictions exclude stale bindings from other paths or iterations. For precise debug variables the step omits any variable with an update in a loop. A skipped iteration might have retired the entry value. Omitting such roots strengthens the obligation, and a live SSA use can still supply the pointer independently.

With LLVM 23 and `--k-induction --max-k-step 2 --memory-leak-check --no-reachable-memory-leak`, both the live-register and stack-slot regressions went from UNKNOWN to a proof at bound one on ILP32 and LP64. The negative case, where the only slot belongs to the departing frame, stayed UNKNOWN at two and reported forgotten memory on the helper return with a maximum of six.

For a paired check I ran the 40 valid-memsafety tasks in SV-Benchmarks `c/memsafety` at `eb5dbd4c217` with their declared widths and a maximum bound of two. With 15 seconds per run, both builds gave 17 failures, two proofs, 11 UNKNOWNs and nine timeouts in common. The remaining task, test-0513, gave UNKNOWN on main and timed out on the branch. Running that pair alone with a 40-second limit yielded UNKNOWN on both. The definitive verdicts agreed with the task truth values. The sample gives no verdict comparison for the nine shared timeouts.

Follow-up issues: #1440 (lifetime changes across iterations).

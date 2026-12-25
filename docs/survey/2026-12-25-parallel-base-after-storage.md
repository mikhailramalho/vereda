# Continue parallel base checks after induction runs out of retained storage

## Protocol

The induction step runs in the parent. Returning UNKNOWN from the parent
claims the result and kills its child, even if the child could still
finish the base checks. On 58e3b86ed the sequential driver already kept
the base alive when a step exceeded its retained-storage allowance.

Use the same retirement condition in both modes. The parent releases the
retained steps and its own copy of the base prefix. It consumes subsequent
bound messages without attempting any more steps. The existing reader
still forwards a definite base result immediately. An inconclusive base
sends the end marker behind the last bound, so draining the queue also
acknowledges that result. The child keeps ownership of its solver, stdout
and witness, and the parent still collects its exit status and peak usage.
A disconnected worker without a result still gives UNKNOWN.

The allowance, split address-space limit and independent base schedule
are unchanged. Waiting for a base that cannot finish can now cost the
rest of the run's time or memory allowance.

## Measurements

Run 51737271271 returned UNKNOWN on 408 storage stops. Sequential run
51737267461 solved 74 of these. For a paired local comparison we selected
all 74 plus eight controls unsuccessful in both runs. On 58e3b86ed all
82 reproduced the parallel storage stop. With this change and a 60 CPU
second measurement limit, 61 of the 74 finished with the expected result.
All 46 counterexamples and 15 proofs finished. Of the 61, 42 were TDX,
seven arrays, seven sequentialized programs and five drivers. The witness
writer produced 60 witnesses. The s3c-hwmon scalar summary also lacked
a witness in sequential mode. All eight other controls timed out.

The AWS priority queue case finished in a separate 85.5 CPU second run.
The twelve remaining neural cases exceeded the CPU or memory allowance.
For poly_32_32_32_32_thresh_0 the parallel base at k=63 had 33 inputs in
the floating-point box check, including 32 unresolved IEEE bit conversions.
The sequential base reached the same bound between step retries with
one input. Enabling bounded reductions and retaining base header samples
in diagnostic builds did not remove that difference.

The small regression uses enough live accumulators to exhaust a one-unit
folded-term budget at induction entry. At both pointer widths the previous
parallel driver returned the storage diagnostic for all three variants.
The new driver matches the sequential results, with exit 0 for complete
unwinding, 1 for a late failure, and 2 for an open bound of eight. The
first two also wrote correctness and violation witnesses respectively.
A separate protocol test covered early and delayed results, disconnects
and queued messages up to 64 MiB across 248 runs. All 26 focused checks
passed. The broader induction and parallel selection had 2,343 passes
and 123 skips including a 300-second timeout in the sequential KNOWNBUG
is_pointer_invariant_list.

Follow-up issues: #1821, #591

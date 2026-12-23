# Recover a concrete witness before expanding a discarded array prefix

The array reduction survey recorded a SAT base query for condnf. The model
chose a length of 268435456 and used elements zero and N minus one. A
violation witness has to supply each earlier nondeterministic return in
sequence. The later scalar summary cannot supply a concrete execution, so
the witness writer would discard the entire prefix after expanding it.
The solver had already found the violation in milliseconds.

For a trace containing both kinds of summary, preflight the scalar
guards up to the target before enumerating returns. A reached scalar
summary or one with an unavailable guard would block the writer. In
that case, retain the diagnostic without building the discarded prefix.

For sequential incremental unreach-call with one property and no explicit
loop bounds, try to recover a concrete trace on a fresh solver after SAT.
Look for the shortest nonempty loop execution, allowing the header to
enter the body and then take the exit. Disable summaries and require the
same property, comment and source location. Use the same concrete model
for the printed counterexample and the YAML witness. Failure to reproduce
the violation leaves the original SAT result and scalar refusal intact.
This adds one walk and solve only on this witness recovery path. It can
also retain the IR during the original query for an eligible trace.

## Validation

The array brief uses the SV-COMP wrapper with k-induction, incremental
BMC, two CPUs and a 60 second limit per task. On ee9b7d23c the baseline
had 28 expected TRUE and 67 timeouts across all 95 tasks. Recovery kept all 28 TRUE,
added one expected FALSE and left 66 timeouts, with no wrong verdict.
The condnf baseline ran out of time. Recovery took 0.40 seconds wall time, peaking
at 49296 KiB. The two nondeterministic return values in the YAML file
were 1 and 2. Replaying those values with GCC -m32 on the original
program reached the assertion in reach_error. The replay harness traps
if the program asks for another input.

The paired regression requires the length to be at least two. It keeps
the original violation and the scalar diagnostic without emitting a
target waypoint. Both examples pass at 32 and 64 bits.

The witness and summary selection passed 596 tests with 222 skipped,
including a separate guarded_witness run with LLVM 23 clang. After
aligning unavailable guard handling and option propagation, I repeated
the affected task (0.50 seconds and 49756 KiB, same replayed values)
and the focused Vereda selection (432 passed, eight skipped).

Follow-up issues: none

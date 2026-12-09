# Outer induction with checked inner unrolling

The step admits one inner loop without requiring a constant SCEV bound.
The outer loop is entered once. The inner loop may be in a direct callee,
including through loop-free helpers. Other shape and lifetime audits stay.
The inner loop unrolls to the base case bound k in each outer iteration.
Its unwinding cuts remain checked in assumed and checked iterations.
An unreachable cut proves that this finite expansion covers the inner run.
Every cut must be UNSAT; SAT or UNKNOWN prevents SUCCESSFUL.
No termination fact is assumed. Inner summaries and endless shortcuts stay off.

The outer havoc gives header phis arbitrary values, retaining only proved
recurrence constraints. LoopWrites visits nested blocks and direct callees.
Existing havoc plans cover their possible prior writes, including inner state
retained across outer iterations. Proven untouched bytes may stay fixed.
Inner phis start at their real entry on each call or outer iteration.
Object identity, size and lifetime stay fixed under the existing audits.
Nested steps rebuild at each k so no old inner cut is lost on resume.

Consider the shortest unsafe execution. If its violating outer iteration
has k predecessors, havoc covers the header k iterations before it.
The preceding hypotheses hold by minimality. Either a checked inner cut
is reachable first, or the final checked iteration exposes the violation.
If the violation occurs earlier than k outer iterations, the base exposes
it unless an inner loop is cut. The step can start at the actual first
outer header and reproduce that cut while earlier hypotheses still hold.
Thus a base without property failures and an UNSAT step imply safety.
The base may still have unwinding cuts. Checking cuts in hypotheses is
essential when the base misses a long first inner run.
Inner transition abstraction was not added; it needs checked early prefixes.

Measured 12 tasks and all 28 properties with expected verdicts from their YAML.
Runs used CPUs 20-39, 4 verifier processes at most, --property-file,
--k-induction, the YAML architecture, and gnutimeout -s KILL 300.
Both builds gave 19 TRUE and 9 TIMEOUT; all 28 verdict pairs were unchanged.
Sum of run wall times was 2711.61 s before and 2711.49 s after.
The initial run omitted adjacent models; both corrected phases replace it.

Heavy-2 timed out for memory safety and reachability in both builds.
Lu.cmp returned TRUE for reachability in both builds.
Trex01-2 timed out for reachability and termination in both builds.
OpenSER returned TRUE for all 3 properties in both builds.
Nested9 returned TRUE for termination; overflow and reachability timed out.
All 4 soft_float variants returned TRUE for all 3 properties in both builds.
Float_req_bl_0880 and float_req_bl_0881 returned TRUE for reachability in both.
Pc_sfifo_3 timed out for all 3 properties, including expected-false termination.
Its reachability step is now admitted. Eval may stutter without running a
thread, so its inner cut stays reachable. No expected-false task returned TRUE.
Detailed per-property verdicts and times are in scratch/benchmark-results.md.

CTest -L vereda: 3474 passed, 5 skipped after 5 model-path failures passed reruns.
CTest -R kinduction: 201 passed, 27 skipped. Both used -j16 with scheduling
slots and a launcher limiting live verifiers to 4. All 12 new runs passed:
2 safe programs prove at k = 5; 4 false programs remain FAILED, in both widths.
All 6 new programs passed native ASan/UBSan with intended error exits.
Leak detection was disabled because the sandbox blocks process inspection.
The may-not-terminate fixture stays UNKNOWN with a checked inconclusive step.

Follow-up issues: #1155 (several inner loops, deeper nests, nests among
sequential loops), #1156 (inner transition abstraction).

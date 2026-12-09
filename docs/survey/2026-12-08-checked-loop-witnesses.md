# Checked loop candidates in correctness witnesses

A k-induction TRUE answer can now carry unlabelled format 2.0 loop invariants.
The driver exports surviving candidates only after every loop step succeeds.
The walker records entry and post-havoc checks separately. An unchecked
candidate cannot qualify. A second guard comes from the reachable base walk.
The driver requires that guard to be satisfiable with exact division equations.
This excludes a later sequential loop that the base case has not reached.
Candidate generation, assumptions and proof obligations are unchanged.

The analysis stage translates header phis through plain #dbg_value records.
Global scalar cells use their debug declarations. Declared alloca metadata
from #dbg_declare also participates in detecting shadowed local names.
The current producers do not propose local alloca cells as candidate terms.
The renderer requires lexical visibility and rejects ambiguous names, inline
locations, fragments, volatile and atomic types, and stale preheader values.
Globals need a preceding definition in the same file. Earlier extern
prototypes and declarations in included files are not reconstructed.

Scalar ranges use C comparisons. Wrapping sums use unsigned long long
arithmetic and explicit narrowing to their 8, 16, 32 or 64 bit unsigned type.
This preserves the checked bit-vector predicate without signed overflow.
Boolean and wider integer terms are omitted. Source text must confirm the
loop keyword at the debug line and column. Empty output stays content: [].

ESBMC 8.8.0 is installed at ~/tools/esbmc/build/src/esbmc/esbmc.
Its correctness validator rejected two initial witnesses containing a for
initializer variable: it inserts the annotation before that declaration.
Such names are now omitted using their lexical scope. There were no invalid
witnesses in the final measured sets. One witness was too weak to prove its task.

The subset measurement takes the first RUN of eligible C tasks selected by
ctest -R kinduction. It ran 101 tasks with their original flags: 36 were TRUE
by k-induction, 2 finished without induction, 31 were FALSE and 32 UNKNOWN.
Only the 36 induction proofs select the cohort. Their witness runs request
--property unreach-call. Of those 36, 12 have non-empty witnesses; ESBMC
confirms 11. kinduction_nested_bounded_callee_safe is UNKNOWN because the
invariant does not suffice for the callee checks. No measured verifier timed out.

The SV-Benchmarks cohort is the first 20 induction TRUE tasks, in stored
order, from ~/tools/svcomp27-esbmc/vereda-kind-sample/results.json.
All 20 remain TRUE by k-induction at --max-k-step 3. Five witnesses are
non-empty and ESBMC confirms all five. Sampling did not use witness contents.
Runs use CPUs 70-79, four workers, 60 second external timeouts and 7 GiB.
Validation uses --validate-correctness-witness and k-induction up to bound 10.
Scripts, task lists, YAML and validator logs are under scratch/measure*.

The 3491-test full run had 3483 passes, 5 skips, one harness timeout waiting
for verifier slots, and two expectations failing after an unused fixture was erased.
The fixture now keeps its late global live through a callee. All 24 new runs pass.
The timed-out check_flags passes alone; all 3486 non-skipped cases are covered.
ctest -R kinduction passes 189 tests and skips 27, with no failures.
ESBMC confirms four new fixtures and rejects a deliberately false interval.
The 12 new C examples also run natively with address and undefined-behaviour
sanitizers and deterministic nondeterminism stubs. Leak detection is disabled
because the sandbox prevents LeakSanitizer's ptrace check.

Follow-up issues: #1173 (stable arguments and preheader memory values, extern
visibility, disjoint scopes, bounded callees).

YAML loop invariants as checked candidates (#1099).

The front end now accepts --invariant-witness with SV-COMP YAML 2.0 or 2.1.
The existing src/witness writer emits 2.0 with an empty invariant_set.
There was no reader. The optional reader uses PyYAML.

witness_input.py reads loop_invariant claims in c_expression format.
Clang's AST supplies the while/for condition ranges and parses each claim.
The front end emits audited AST nodes into a source copy as a comma
expression containing __VERIFIER_loop_invariant. Calls, assignments,
increments, volatile accesses and potentially undefined operations are skipped.
Marker declarations with attributes or definitions are rejected. A false
regression aliases the marker to assume and confirms that the claim is skipped.
Logical operands are made eager after the totality audit, giving a header DAG.
Bad locations, syntax and unsupported expressions produce an INFO message.
Each claim is trial-compiled separately. A failed final compile falls back to
the original source. Line directives and prefix maps preserve source names.
The reader and splice are separate functions for future witness validation.

After the final IR pass, the loader records the Boolean value at the marker's
block and removes the call. Constants are metadata operands; other values
are named in the function symbol table. Analysis reads this record immediately.
Candidate now also carries an i1 predicate. The walker recomputes its DAG from
each arrival's phi values, memory and facts, restoring temporary bindings.
The existing hook checks entry and preservation and drops refuted candidates.

Tests use 19 C sources and 16 handwritten YAML fixtures, including four false
programs, entry and preservation failures, invalid locations, invalid C, calls,
assignments and increments. The final kinduction subset passed 208 tests and
skipped 27 in 18.17 s. This includes all 19 new regressions.
The full vereda suite ran 3486 cases in 397.90 s: 3480 passed, five existing
cases skipped, and libm_fold failed because the timeout wrapper changed its
source-directory lookup. After supplying both source paths to that wrapper,
the isolated libm_fold rerun passed in 32.64 s. The aggregate is 3481 passes
and five skips. LLVM's verifier accepted the emitted invariant metadata.
All 19 new C sources passed native ASan/UBSan at three finite schedules each.
The four false programs reached their intended assertion failure natively.
Malformed YAML, unsupported versions and incompatible checking modes were
also checked manually and preserved the native verification result.

I measured one sequential run per case on CPUs 0-19, LLVM 23.1.6 and Bitwuzla,
with --k-induction --max-k-step 3. Wall times include the front end and clang.
The small const copy took 0.142 s without and 0.232 s with its witness.
The eq1 copy took 0.140 s without and 0.218 s with its witness.
Both already prove at bound 1 without a witness in this checkout, unlike the
older survey's baseline. Unchanged benchmark copies also prove under -m32:
const took 0.145/0.219 s and eq1 0.147/0.233 s without/with their witnesses.
The bitwise relation regression is UNKNOWN without its witness in 0.154 s
and proves at bound 1 with it in 0.220 s. Logs are under scratch/.

The importer currently skips division, shifts, signed arithmetic that may
overflow, indirect memory and floating point. It skips arithmetic claims when
unsigned-overflow instrumentation would observe them, and all imports under
uninitialized-read checking. No external verifier or ReachSafety sweep ran.

Follow-up issues: #1158 (measure invariants from other verifiers over
ReachSafety), #1159 (do-while placement and more expressions). Correctness-witness
validation with the shared splice stays with docs/plan.md §7.5.

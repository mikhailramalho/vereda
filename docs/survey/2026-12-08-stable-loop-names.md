# Stable source names in loop witnesses

This records a change that was measured and not adopted: it gains no witness
in either cohort, and it adds a clang AST pass to the front end. Its code is
not in the tree; the branch was kept out of main.

The renderer accepts an argument when every debug assignment to its parameter
still names that argument. A changed, killed, fragmented or address-based
parameter is omitted. A dominating load can name a declared scalar alloca.
The cell must not escape. Stores and calls using its address are rejected
when they can execute between the read and a visit to the header, including
backedges. Other pointer uses are omitted. Volatile and atomic values remain
excluded. Candidate generation and proof obligations did not change.

For witness requests, the C front end asks clang for its AST with the same
preprocessing flags. It records file-scope declarations preceding each
function definition as metadata referring to the function and global values.
This covers earlier extern declarations and included declarations without
parsing C declarations in the analysis stage. Bare IR keeps the old rule.
A local declaration shadows only inside its scope and after its declaration.
A declaration in the loop body or a disjoint scope no longer blocks a name.
The included-shadow fixture initially produced an ESBMC-rejected annotation.
DILexicalBlockFile wrappers hid its enclosing scope. Scope comparisons now
ignore these location wrappers, and declaration lines are compared only
within the same file. The fixture now requires an empty witness.

Before changes, temporary renderer diagnostics counted 0 affected tasks for
arguments, 0 for preheader loads, 0 for global visibility and 0 for scope
clashes in the measured cohorts. These requested rules tie at 0 tasks.
The witness runs of 21 subset tasks and 14 SV tasks propose no candidate.
The remaining omissions include for-initializer scope and unchecked candidates.
Source naming alone cannot increase this cohort's witness count.

The subset is the same 101 eligible C tasks selected by ctest -R kinduction,
using each first RUN. It gives 36 induction TRUE, 31 FALSE, 32 UNKNOWN,
1 other TRUE and 1 dump-only completion. Baseline and changed runs both give 12 non-empty witnesses.
ESBMC accepts 11 and answers UNKNOWN for the bounded-callee task. The other
witness attempts give 23 empty witnesses and 1 crash in both builds:
kinduction_rebuild_safe crashes with the unreach-call witness flags; the
#1174 PR now leaves the witness empty when the base walk is not retained.

The same first 20 induction TRUE entries from the stored SV results remain
TRUE using their YAML data models and unreach-call property. Baseline and
changed runs both give 5 non-empty witnesses. ESBMC accepts all 5.
No measured cohort witness is rejected. Runs use CPUs 70-79, four workers, external
60-second timeouts and 7 GiB. ESBMC 8.8.0 validates with
--validate-correctness-witness --witness and k-induction through bound 10.
Scripts, task lists, YAML and logs are under scratch/.

The bounded-callee witness constrains outer but not the parity of value.
ESBMC havocs value and finds an odd value at the callee check. Adding a
proved global recurrence or parity candidate exceeds this naming change.

The fixtures cover five accepted forms, three rejection rules and five
reachable violations. All 28 fixture runs pass. ESBMC accepts all 10 positive
witnesses across both data models. All 14 C examples run natively with
address and undefined-behaviour sanitizers and deterministic builtin stubs.
Leak detection is disabled for the sandbox. The full suite has 3512 passes
and 5 skips. The k-induction run has 189 passes and 27 skips. Neither fails.

Follow-up issues: #1176 (candidates for proofs that have none), #1177 (parity
and global recurrences for the bounded callee).

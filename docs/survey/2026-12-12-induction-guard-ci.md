# Checking k-induction guards in CI (#1130)

The earlier inventory had 85 mutations. Fourteen anchors no longer occurred
and four had multiple matches, including the two candidate sites. The old
cross-step anchor compared list sizes. The driver now compares candidate
contents and invalidates dependent retained steps. The replacement disables
that propagation at the comparison. Three refusal sites for loop nesting
and constant bounds have disappeared from the implementation. I removed
their stale rows and kept the surviving identifiers stable.

## What counts as evidence

Run `cmake --build build --target check-guard-mutation` after configuring.
The Tests workflow runs this target on main and on pull requests touching
the walker, analysis, driver, k-induction tests or audit machinery. Incomplete
file lists default to running the check. The target passes the configured
toolchain and dependencies to an isolated build. The copy contains only
build inputs and tests, so arbitrary sibling build trees stay out of it.
The controller builds both model libraries and a pristine verifier, tests
each distinct input, then rebuilds after exactly one substitution at a time.
It restores the copied file even on exceptions. A subsequent build must
therefore incorporate any restoration as well as its own mutation.

Every manifest row must have a unique anchor and a test file. A `baseline`
field enrolls a negative program in CI. Each RUN must satisfy its header
on the pristine copy and give the pinned FAILED or UNKNOWN. The mutant must
fail that same RUN with SUCCESSFUL. UNKNOWN is useful where a refusal or
unwinding obligation blocks a proof before the bug is in the base case.
It is the program's reachable error that makes SUCCESSFUL wrong.

The regression runner's opt-in strict mode requires one verdict and its
matching process status. A crash after printing a verdict, a timeout, a
build failure or a changed diagnostic cannot establish a false proof.
Previously the controller combined exit codes across RUN lines and compared
whole verdict lists. A failure on one run could mask an unrelated verdict
change on another. The new check pairs results by run. Logs and results
remain in the build's scratch directory and CI uploads them on failure.

Rows without a baseline are hypotheses. Running the controller directly
with positional mutation names investigates selected rows. With no names
and no `--ci` it attempts the entire inventory and fails on survivors.
An exploratory verdict change can expose lost precision or a safe test
becoming provable. Neither observation suffices to enroll a negative test.

## New programs

The nondeterministic memory test constrains the next unsigned word to the
old word plus one. The fifth write reaches five. Omitting the destination
from the write set retains the initial zero at the arbitrary header.
The earlier test allowed an error immediately after one write, within the
step itself, so retaining the initial value could still expose the error.

The shifted pointer test initializes each node's link to itself. The
backedge adds one to the loaded pointer. A closure following only the
unshifted links stays at the first node, missing the fifth successor.
Both loops run five times and both safe twins check for six. All accesses
are in bounds, including the pointer comparisons.

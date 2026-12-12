# Finite read-only search transitions (#1259)

The checkout lacks the quantified prefix from #1140. Its implementation and
survey survive on the local kind/1140 branch. This change uses a finite
construction that works with the current term builder. It needs neither a
quantifier nor a trip count from ScalarEvolution.

## One path to the latch

After loop simplification and LCSSA, a short-circuit conjunction often has
several exiting blocks. For example, in `*p && *p == b[i]` the first test can
leave before the load of `b[i]`. Evaluating both sides on the same guard
would report an out-of-bounds access when the sentinel is at the end of b.
Each conditional branch must have exactly one successor inside the loop.
Following those successors gives the order of the reads and tests.

The walker encodes this path once per loop, with empty path facts and
formal parameters for header phis, live-ins and load results. It saves
expressions for the addresses, exits, outgoing LCSSA values and simultaneous
phi updates. The allowed integer operations and GEPs are terms that support
substitution. The template contains no memory snapshot. A second call can
change the target, the source pointer, the bytes, or all three.

## Exact prefix

Start with the incoming guard and phi tuple. Instantiate each event in order.
For an exit condition C under guard G, send G and C to the exit with the
values on that edge, and continue under G and not C. On a load use the
current pointer, including any object choice, for both the value and the
access checks. Only the path that got past all tests takes the next tuple.
By induction each guard describes exactly the executions reaching that
event. The exit guards are disjoint and retain the first match.

A continuing iteration must visit a previously unseen location in the
incoming map of known bytes. That finite set bounds construction even for
a cyclic scan. The set supplies no assumption about the program. Only a
continuation that folds to false establishes completeness. Until then all
exits and access checks are provisional. If progress stops, ordinary walking
starts from the original arrival. This also preserves the usual unwinding
obligation when the sentinel is missing. An unresolved dereference, extent
or initialisation check likewise sends the whole loop to ordinary walking.

The cache belongs to one walk. It does not change arbitrary-header induction
transitions. Termination, threaded programs, leak root tracking and
multi-property walks keep their existing handling.

## Verification

At bound one the joined-pointer and repeated-call pairs changed from UNKNOWN
to the expected assertion failures and proofs on both widths. Across 81
runs of 54 tasks, the 35 successes and 36 failures from main were preserved
with identical failed property lines. Two termination runs stayed UNKNOWN.
The CTest halves needed continuation batches. All 5,394 cases were covered,
with eight marked skips and both native sanitizer harnesses passing on
separate reruns. ASan and UBSan on the new tests agreed with both choices
of source. The 64-bit binaries ran directly. The sandbox rejected the
32-bit syscall ABI, so the 32-bit binaries ran under QEMU.

Follow-up issues: Support symbolic prefixes without materialised bytes and compound branches that reconverge inside the loop.

# Checked remainders for conditional global counters

The December 8 observations in #1212 no longer reproduce on the supplied
main binary (d7e67cdc8). In vnew2, the header range ends at 20,000,004
exclusive. When n is positive the exit value is positive. The only
possible nonzero multiple of SIZE + 2 in that range is 20,000,003.
The three counters are equal and their checked residues modulo three
exclude that value. Main reaches the exact step after division abstraction
and proves it at bound one.

In iftelse, main checks that j and the wrapping difference i − j both
have clear sign bits. With i in the checked range this implies j ≤ i.
In particular the spurious transition from i = 6 and j = UINT_MAX is
excluded. Main keeps the remainder candidate and proves the first step.
Fixed strides on scalar globals also already support odd moduli.

## A remaining case

A conditional call can leave a global unchanged or advance it by one
of several constants. The old global analysis required a fixed execution
count and one constant addend. The safe regression has an outer counter
advancing by six and an optional call whose addend is three or six.
Main gives UNKNOWN through bound four at both widths.

The global analysis now carries the possible deltas through direct
calls. It collects constant alternatives through phi and select, negates
subtrahends at the cell width, and adds zero for a store or call that
can be skipped at the current loop depth. Only a single stride feeds
the affine recurrence producer. The existing fixed-count multiplication
cannot in general describe repeated choices, since two calls can choose
different increments. The analysis declines such scaling for alternatives.
It still rejects multiple stores to a cell and recursion.

For the safe regression the deltas are 0, 3 and 6. Their gcd gives the
candidate value % 3 = 0. A residue alone permits UINT_MAX + 3 to become
2. The same bound proposals used for header phis now apply to globals
with varying nonnegative strides bounded by the exit counter's stride
and a common constant start. At a header with i ≤ 300, the two sign-bit
checks imply 0 ≤ value ≤ i. Each update adds at most six while i < 300,
so the global cannot wrap. Entry and preservation check these claims
against the actual memory state, including call effects. No claim is
accepted on the strength of the syntactic update analysis.

The twin starts at 4,294,967,289. Taking the call and choosing three on
all three iterations produces 4,294,967,292, then UINT_MAX, then 2.
The initial residue holds, but preservation fails and the exit check
has a reachable violation.

## When the residue leaves the step inconclusive

The review of #1747 found a lost answer when the error was reachable
after 400 iterations. The residue and both bounds were inductive, but
the error tested equality with 2397, itself a multiple of three. Resuming
the strengthened step carried the extra obligations into every extension.
The solver could spend the entire run there before the base reached the
error.

Only the new conditional global proposals carry a marker. If their own
header's step settles inconclusively after trying them, the driver removes
the surviving group and discards the retained walk and solver. The usual
candidate-list synchronization invalidates other steps that read the
changed header. The inconclusive result cannot establish safety. A later
proof needs the checks for the remaining claims and the property without
any of the retired assumptions. The concrete base is unchanged.

A step with an abstract inner loop can still refine. A restricted linear
query can still get its full query. Neither retires the group. A successful
step keeps its claims for use by other loops and for the witness. Fixed
global strides retain their existing treatment, and local phis again
require a zero alternative for these bounds.

The deep regression checks equality with 297. No iteration can add more
than six, and 49 additions of six followed by three reach the target in
50 iterations. The test checks retirement and a real FAILED verdict at
both widths without encoding a timing threshold.

## Results

With the same front end, ILP32 data model, unreach-call property,
incremental BMC and k-induction, main and the changed verifier both
prove vnew2, iftelse, loopv1, loopv3 and mono-crafted_12 at bound one.
There were no lost or incorrect verdicts in this sample.

At both -m32 and -m64 the safe test changes from UNKNOWN to SUCCESSFUL
at bound one. Both binaries report FAILED on the twin. The changed
verifier explicitly drops the global remainder before finding the bug.
With both nondeterministic calls returning one, Clang ASan and UBSan
give exit zero and the deliberate error trap respectively. The sandbox
blocked native i386 execution with SIGSYS, so the 32-bit binaries ran
under qemu-i386. The 64-bit runs were native.

After the review fix, c13_false, c16_false, c17_false, c19_false and
c20_false all return FAILED at both widths within twice the corresponding
merge-base time. The c19_false step at depth 255 has five checks and
the base reaches the violation at bound 511. Both c01_safe and c03_safe
still prove at bound one. All 48 focused CTest entries passed.

Follow-up issues: Global updates through multiple stores and repeated mixed strides still need a representation of combined effects.

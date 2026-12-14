# Checked affine reductions after constant fills

The four initial targets from the [array induction
survey](2026-12-12-array-induction-options.md) now pass the base and
inductive step at bound one. This implements the constant-fill part of
#1736. The writer still needs the ordinary written-prefix proof.

## Proposal and check

On the existing induction retry, index constant prefix stores by their
base pointer. A later scan with a unit cursor and a load at that cursor
suggests a stride d for addition or subtraction. Match a header phi or a
load from a fixed stack cell as accumulator. This includes the one-element
arrays that remain in the prepared IR for s4if, s5if and res2o. Take the
constant through the load's sign extension, zero extension or truncation,
then negate it for subtraction. These are proposal heuristics. No load,
branch or arithmetic operation in the original loop is replaced.

For a single entry arrival, save the value of

    accumulator - d * resize(cursor)

in accumulator-width bit vectors. The resize zero extends or truncates.
Check equality to that snapshot on entry, assume it at the arbitrary
header and check it on every real back edge. Each read uses its own path
facts and memory guard. A later scan starts with its own snapshot, which
can include the result of an earlier scan. This gives both cancellation
and accumulation across scans without naming a symbolic total. A wrap
that breaks the relation violates preservation. The original program's
enabled checks remain in the walk.

Writer and reader can use separate zero-based counters. Propose their
ordinary checked counter ranges even if neither passes a counter to
another loop. Without those ranges the new cancellation test reached
bound nine without proving that both scans finish at the same index.

The local claim uses the same entry and back-edge checking machinery as
the prefix. Claims share the hypothesis at the arbitrary header, so a
refutation must discard the dependent step. The ordinary candidate retry
does that. Retirement only retains the proposal for later transitions,
each of which must recheck its own snapshot. No snapshot relation is
exported as an unconditional source invariant. Multiple entry arrivals
and uninitialized-byte checking disable this snapshot technique.

## Measurements

Compared c53ae6ea6 with this change using the same front end, LLVM
23.1.6, camada 0.27 and RelWithDebInfo. Inputs are the YAML-selected
C sources at sv-benchmarks eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26,
all ILP32 and expected true. Used -m32, the unreach-call property file,
--incremental-bmc --k-induction --max-k-step 1, a 30 s KILL limit and
8 GiB address space. Ran serially on CPUs 24-35. Wall seconds include
compilation, one run per build. UNKNOWN here concerns only bound one.

| Task | Base | This change | Base s | This change s |
|---|---|---|---:|---:|
| array-fpi/s4if | UNKNOWN | SUCCESSFUL | 0.30 | 0.60 |
| array-fpi/s5if | UNKNOWN | SUCCESSFUL | 0.30 | 1.60 |
| array-fpi/res2o | UNKNOWN | SUCCESSFUL | 0.40 | 3.20 |
| array-crafted/zero_sum_const1 | UNKNOWN | SUCCESSFUL | 0.30 | 0.80 |

The focused run passed 94 configurations including 20 new ones across
ILP32 and LP64. A late branch changes the update at index four but only
checks the result for lengths above five. It requires a logged rejection
of the affine claim before the reachable failure. The skipped-store twin
requires rejection of the prefix. Other controls change an interior cell
through an alias, extend the bound over an initialized extra cell, and
distinguish 8-bit and 32-bit modular arithmetic from unbounded sums.

GCC 15 at -O1 with AddressSanitizer and UndefinedBehaviorSanitizer ran the
new safe cases for every length 0 through 63 and the false cases through
their first failing length on both widths. Each false case hit its
explicit trap, with no sanitizer diagnostic. The original four ran on
ILP32 for lengths 0 through 64, with leak detection disabled for their
unfreed allocations. These concrete checks only cover the sampled inputs.

The implementation proposes one reduction per scan. General cross-scan
relations over arbitrary contents remain separate from constant fills.

Follow-up issues: #1737.

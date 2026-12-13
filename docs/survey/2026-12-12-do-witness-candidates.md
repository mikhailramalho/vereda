# Checking a witness on entry to a do loop (#1159)

## Which importer?

The checkout at `4a4a4d8ea` and the comparison binary at `d7e67cdc8`
do not accept `--invariant-witness`. The December 8 survey in the issue
belongs to `2825c4023`. That version splices a call into the program.
The later #1099 draft (`b7256a72a`, merged with main on its own branch
at `dee0374f4`) compiles each marker in a private module. Use that
boundary. The branch adds 756 lines including its tests and survey,
before supporting do loops or indirect reads. Bringing in a second
importer here would duplicate that work.

This is a design and reproduction. The only changes to the test suite
are two programs with companion YAML inputs. The regular runs exercise
the original programs at bound 16. Until the importer lands, the YAML
files are inputs for the experiment below.

## Finding the header

For `do S while (E);` the first arrival precedes S. After a continue
or fallthrough, E runs once and a true result leads to the next arrival.
A marker in E misses the first state, observes the final test even on
exit and can see different bindings from those at the head of S.

In the private copy, match the location to the spelling of the `do`
keyword of a clang DoStmt in the requested function. Insert this prefix
immediately after the token, leaving all of S and E intact.

```c
do if ((__vereda_marker((claim)), 1)) S while (E);
```

The comma yields one. The if introduces no loop and requires no search
for a closing brace, semicolon or trailing while. Body declarations
cannot shadow the claim's operands. This works for a single statement
and a compound statement. Inserting after the opening brace also worked
for the compound case. Keep the original module unmodified in both cases.

For production, require a unique main-file location and a literal token
with a known end. Reject ambiguous macro expansions. Check that the
marker call survives in the private loop header after promotion and CFG
simplification. Require a unique corresponding original loop and
available operands of the same types. A label can allow entry below the
marker. Decline a claim if the original loop header cannot be identified
with body entry. Do not reinterpret a location at the trailing test as a
header claim.

## Experiment on the separate #1099 draft

I used the draft's marker loader and walker with a scratch front end.
In `splice_loop_marker` I added the prefix above for a literal DoStmt
at the requested byte offset. I removed the slash rejection from
`check_marker` for the experiment. The draft already accepts remainder
and signed addition in the unreach-call mode. The original verification
flags and program were unchanged.

Use each `tests/vereda/do_witness_*.c` with its same-stem YAML,
unreach-call, `--k-induction --max-k-step 4`, once per width. ILP32
and LP64 agreed.

| Program | Draft as supplied | Prefix experiment |
| --- | --- | --- |
| safe | UNKNOWN, no markers | SUCCESSFUL by induction at one |
| false | FAILED, no markers | FAILED at i = 2, x = 36 |

All four claims arrived at `%do.body`. Both runs dropped `i != 0`
and retained `i + 1 <= 12`. The trailing test would see i from 1 to
12 on the safe execution. Both arithmetic claims independently suffice
for the proof. Starting at zero, multiplying by three and adding eight
preserves divisibility by eight even across unsigned wrap. Adding nine
breaks preservation immediately. Both arithmetic claims were dropped
on the false program. Substituting a single comma-expression statement
for the compound body gave the same verdicts with the division claim.

Separate probes with `1 / i == 0`, `x % i == 0` and
`i + 2147483647 > 0` were all refuted. The safe run stayed UNKNOWN
at four and the failure remained visible. The loader rejected
`(&x)[i]`, `*(&x + i)` and a null dereference as unsupported reads.
These results do not establish that removing the slash check implements
C definedness. Clang may already have folded an undefined expression
or introduced poison before the walker sees it.

## Baseline comparison

I ran all ten loop-invariants tasks plus infeasible-control-flow/conflict_branch4
with ILP32, unreach-call and k-induction up to 12. Main and this checkout
agreed on every task. Both returned FAILED on linear-inequality-inv-b,
UNKNOWN on linear-inequality-inv-a and linear-inequality-inv-c, and
SUCCESSFUL on the other eight, including const and eq1 from the cited
survey. All nine answers agreed with the task YAML. This comparison
exercises the unmodified verifier without import.

## Total candidate design

Keep the typed expression before optimization. Resolve leaves through
the draft's declaration matching and use clang's promoted operand types
and target widths. Compile pure nodes to pairs (defined, value). The
candidate is **defined and value != 0**. A reachable undefined evaluation
refutes the candidate. It cannot prune a program path or emit a violation.
Use the same predicate on entry, as an induction hypothesis and on every
checked successor. Retain normal candidate removal and dependent retries.

* Use bit vectors for integer values. Extend signed operands before
  addition, subtraction, multiplication or negation and check that sign
  extending the truncated result recovers the wide result. Unsigned
  results wrap. For both division and remainder require a nonzero divisor
  and exclude signed minimum with minus one. Select a harmless divisor
  of one when invalid before building the operation. Preserve the false
  definedness bit.
* Compute definedness along evaluated paths. For `a && b` use
  `D(a) && (!V(a) || D(b))` with Boolean values. For `||` reverse the
  polarity of the left value and for `?:` select the chosen arm's
  definedness. Reject side effects, atomic and volatile accesses.
* Resolve pointer roots in the original header state. A marked alloca
  has no identity there and taking an address can prevent promotion in
  just the copy. Decline unavailable roots. For a known array retain its
  subobject bounds and compute the scaled offset at sufficient width
  before narrowing. Require provenance, lifetime, non-nullness, alignment,
  initialized bytes and an in-bounds read of the target type. Reject
  accesses for which the active memory model lacks that evidence.
* Evaluate on the arrival's phis, facts and a private view of its memory.
  In `Walker::holds` the scalar global case already copies the memory
  state. An indirect load also needs the arrival's access context and
  path decisions. Reuse the predicates behind `accessChecks` without
  issuing assertions or adding constraints. Restore all temporary
  bindings and context. Require the induction state to represent every
  mutable object the candidate can read, including aliases on backedges.
  See the [memory object survey](2026-12-12-memory-object-candidates.md).

The next tests should distinguish a guarded null or zero divisor from
an evaluated one, include signed minimum remainder minus one, and write
through an alias between two header visits. Each needs a false program
whose error survives the proposed claim.

Follow-up issues: integrate do placement with the separate #1099 importer, preserve typed arithmetic guards before folding, and support checked indirect reads from induction memory.

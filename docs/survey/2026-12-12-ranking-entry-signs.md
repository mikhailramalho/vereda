# Inductive sign invariants for per-loop ranking (#1056)

The scalar walk keeps an enclosing phi arbitrary because its initial value
can change before the next entry. The existing flat-loop guard proof only
uses branches outside all loops in total integer functions. Even a complete
prefix walk starts the target iteration with arbitrary non-affine phis.
For example, starting with step 1 and replacing it by 2 when it is 1
preserves positivity, but an arbitrary step could be zero.

## Proof

Compute the possible signs of every integer SSA definition across all its
dynamic executions in the function. Start instruction sets empty, take
arguments, unknown producers and unsupported values as unrestricted, and
propagate additions to users. Each definition gains at most three signs.
A phi takes the union over all incoming edges, including preheaders,
backedges and enclosing-loop updates. Selects admit both values. For total
integer operations, apply LLVM ConstantRange transfers to each combination
of operand signs, keeping literal operands exact. These operations use the
original bit width and no overflow promises. In particular a narrowing
conversion can put zero back into the set.

A comparison with a literal can filter the signs of the tested SSA value
on the corresponding branch edge or where that edge dominates the use.
For a phi the use is on its incoming edge. For an external loop input the
use is at the header. A path from the definition to that use cannot bypass
the dominating edge, since the definition itself can be reached without
taking its own later test. This also applies when the test is repeated.
Guard refinement requires an audited dependency graph. Mark unsupported
producers and propagate that mark to users through cycles before filtering
any edge. This excludes guards derived from undef, poison or unsupported
arithmetic. Simple loads are opaque roots. Each load starts unrestricted.
Testing a loaded integer constrains only
that SSA value, never another read of the address.

At closure, induction on the sequence of executed instructions puts each
concrete result in its set. In particular, this argument needs no bound on
how many times the target is entered. Conjoin the proved sign restrictions
on header pre-state terms and scalar external bindings with the continuing
transition. The exact strict-descent query and the audit of every other
loop and call are unchanged. The analysis does not execute an enclosing
loop or assume that its first iteration represents the rest.

## Validation and limits

The new regressions gain eight TRUE verdicts at 32 and 64 bits combined.
They cover a changing target phi, a changing enclosing phi, a preceding
loop and a guarded load inside an outer loop. The zero-step twin still
reports FALSE_TERMINATION at both widths. A wrapped step and a reload
after a store of zero stay UNKNOWN. ASan+UBSan runs agreed with these
behaviors, with native 64-bit execution and emulated 32-bit execution
because native i386 execution was not available.

The five named examples already passed on main. Bangalore-2, Stockholm-1,
AliasDarteFeautrierGonnord-SAS2010-speedpldi4 and both available variants
of b.03 and b.09 retain TRUE under LP64.

Signs cannot generally express relations between two independently varying
values. The existing prefix proof remains useful for such relations. A
guarded scalar load also does not establish a persistent memory invariant.
The target loop body still has to pass the total integer audit.

Follow-up issues: #1714 (relational invariants across re-entry), #1715 (invariants over memory across stores and reloads), #1716 (caching the analysis).

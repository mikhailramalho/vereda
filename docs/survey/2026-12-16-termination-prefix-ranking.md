# Ranking after calls on the path to a loop

Issue #1920 tracks three termination proofs lost when #1912 removed
helper inlining. At `621ec3fc4`, all three return UNKNOWN at both data
models with an unwind bound of three. The two guard helpers constrain
the loop bound only on paths returning to the caller. The chain also
needs the value returned by the call on the backedge.

## Prefix and transition

For a function with a single loop, ranking can walk from arbitrary
integer arguments when the entire function and its reachable callees
pass the integer audit. The existing call graph check rejects recursion,
loops in helpers and irreducible helper control flow. This route excludes
memory operations. It accepts an unreachable terminator immediately
after an external abort. The ordinary walker drops that path, applies
blocking verifier assumptions and merges the guards of all returns.
A helper with an early return can therefore admit values excluded on
its other arm. The scalar fallback retains its previous admission rules.

During this walk, straight-line integer helpers can share results.
The audit visits callees before callers to exclude any transitive use
of nondeterminism, assumptions or abort. The cache is local to one
transition and keyed by function, path guard and argument term identities.
A call outside this set still runs in its own frame with fresh choices.
No helper body is inlined into the termination proof copy.

## Modular distance

The transition supplies the actual backedge expression, including the
result of a call. If it is the header counter plus a nonzero even constant
with k trailing zeros, addition modulo 2^w preserves the low k bits.
The constant preheader value establishes the residue on entry.

For a header equality or disequality against a loop-invariant bound,
consider the unsigned w-bit distance `bound - counter`. Ranking asks
whether any continuing transition in the entry residue class leaves
this distance unchanged or increases it. Only UNSAT proves descent.
This handles unsigned wrap without assuming that the bound is reachable.
An inconclusive query leaves the usual ranking synthesis available.

## Results

Wall times in seconds include the front end. These measurements used
`--property termination --unwind 3`, running the two widths concurrently.

| Test | Main 32 / 64 | With prefix and stride rank 32 / 64 | With result sharing 32 / 64 |
| --- | --- | --- | --- |
| termination_assume_abort_if_not | 0.166 / 0.168 | 0.156 / 0.160 | 0.156 / 0.158 |
| termination_assume_called | 0.161 / 0.178 | 0.154 / 0.153 | 0.152 / 0.151 |
| termination_helper_chain | 17.028 / 16.981 | 4.148 / 4.125 | 0.154 / 0.153 |

Both changes together recover all six TRUE answers. The three tests
return to CORE. A stride-four example starts at five and can wrap
before reaching one. Three controls admit a bound of three through
independent choices, an early return or a parity-only constraint.
None may prove termination because the counter remains one modulo four.

Follow-up issues: none

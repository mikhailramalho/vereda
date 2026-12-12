# Carrying checked affine relations across sequential loops

Issue #1686 follows the guarded scalar exporter. In the guarded regression
and loop-invgen/half_2, Vereda proves the program by induction at bound one.
ESBMC 8.8.0 accepts initiation and preservation for both loop annotations
but reports UNKNOWN for reach_error after havoc. The later annotation only
bounds j. The step also knows that k + j equals the exit value of k from
the earlier loop. That value is a single-input LCSSA phi, an SSA copy on
the exit edge. Printing it as k would confuse two different states.

## Projection at the later header

Write K for the first loop's final k. Among the checked first-header facts are

* i + 2 K = 2 n modulo 2^32
* 0 <= i <= 1000001
* the signed interpretation of n - K is nonnegative
* if n >= 0, the signed interpretation of i - n is at most one.

The first loop exits directly from its header. These facts hold on the
exit edge even when the loop takes zero iterations. At the second header
substitute K = k + j and eliminate i = 2 (n - k - j), all at the original
width. This needs no surviving C name for i. The nonnegativity bound on
n - K matters. Doubling alone loses the high bit, admitting a second
solution with a negative k even for small positive n. The guard on the
overshoot bound matters too, since negative inputs skip the first loop.

The exporter combines only retained predicates with both checks discharged
and a reachable base visit. It requires the exit copy to dominate the
later header and takes the old phi from the header on its sole incoming
edge. No mutable global cell can stand for an old value. Each substitution
solves an unconditional singleton affine equality by modular inversion of
an odd coefficient. Even coefficients, guarded equalities, products, store
claims and remainder constraints cannot supply a substitution. A projected
range keeps its original guard and remainder. The ordinary C renderer
still checks scope, debug assignments and widths for every remaining name.
Projection runs only after proof and supplies no hypothesis to the verifier.

## Checks

The regression evaluates the generated predicates at every visited header
and rejects two spurious later states with n = 4 and j = 1, one with k = 0
and one with k = -2147483647. A safe and failing pair overwrite i between
loops. With nondeterministic input fixed to two, the safe program returns
and its twin reaches the error on its first later iteration. Both data
models ran with Clang 21 ASan and UBSan. The host blocks direct 32-bit
execution with SIGSYS, so qemu-i386 ran the sanitized ILP32 binaries.

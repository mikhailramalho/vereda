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

The compiled predicate test now groups independent inputs by width,
signedness and guard. This keeps the sanitizer pass from instrumenting
all locals in one function. All 17,408 generated assertions and their
order are unchanged. The supplemental checks passed with ASan and UBSan
at ILP32 and UBSan at LP64. The 8 GiB address-space limit prevents the
64-bit ASan runtime from reserving its shadow memory.

## Validator results

The supplied main binary (d7e67cdc8) predates guarded export. I also built
the unchanged issue base (7e3b39f2) to isolate projection. Each named case
has five annotations on supplied main, nine on the issue base and fourteen
with projection. The five added annotations are the projected interval,
parity, signed nonnegativity bounds on n - K and i, and guarded overshoot.
Some are redundant, but all follow from the checked conjunction.

| Input and model | Supplied main | Issue base | With projection | ESBMC properties passed |
| --- | --- | --- | --- | --- |
| Guarded regression ILP32 | UNKNOWN | UNKNOWN | SUCCESSFUL | 6/6 |
| Guarded regression LP64 | UNKNOWN | UNKNOWN | SUCCESSFUL | 6/6 |
| half_2 ILP32 | UNKNOWN | UNKNOWN | SUCCESSFUL | 5/5 |

ESBMC 8.8.0 ran correctness-witness validation with k-induction through
bound ten, unreachability intrinsic recognition, standard checks disabled
and multi-property reporting. All three changed runs report an inductive
step at bound two. ESBMC also warns that unwinding checks were disabled
and a loop was cut short. The table reports the validator's verdict and
property counts under those settings. An exit code or a successful step
message alone is insufficient. Even the original UNKNOWN half_2 run
reports a successful step at bound three.

## Sample

I ran all 28 expected-TRUE unreach-call tasks in loop-invgen with their
declared models, Clang 23, k-induction through bound ten and a 60-second
external limit per invocation. Both supplied main and this change give
the same 24 induction proofs and four complete unwindings. No answer was
lost or contradicted. I checked every nonempty induction witness with the
ESBMC settings above, counting a confirmation only for SUCCESSFUL with all
properties passed. Empty witnesses stay in the induction denominator.

| Build | Induction TRUE | Nonempty | Annotations | Confirmed |
| --- | ---: | ---: | ---: | ---: |
| Supplied main | 24 | 14 | 35 | 2 |
| Issue base | 24 | 14 | 45 | 3 |
| With projection | 24 | 14 | 50 | 4 |

The unchanged issue base also gave the same 28 verdicts and proof methods.
Of its 14 nonempty witnesses, thirteen had identical
source lines and predicate strings to the changed build, so their validator
results are shared. The sole change is half_2. NetBSD_loop and id_build
already validate on supplied main. MADWiFi-encode_ie_ok gains its relation
from the earlier exporter. The guarded regression is separate from these
counts.

Five changed witnesses remain UNKNOWN (apache-escape-absolute,
apache-get-tag, fragtest_simple, nest-if3 and sendmail-close-angle).
ESBMC could not locate the injection sites in string_concat-noarr on
either build. SpamAssassin-loop, heapsort, nested6 and nested9 exceeded
the external validation limit, including a second serial attempt with a
90-second limit. Supplied main gives UNKNOWN for heapsort and nested6
and also hits the limit on SpamAssassin-loop and nested9. None of those
outcomes establishes a rejected invariant.

Follow-up issues: generalize projection to merged exits and multiple hidden counters, investigate remaining inconclusive validations and the string_concat-noarr injection error.

# Scalar reachability witnesses (#2003)

The early unreach-call proof previously wrote an empty invariant set for
witness_global_safe. Its fixed point supplies an equality for the mutable
global at each loop header with a constant input. We read that input after
the work list drains, since a back edge or another caller can invalidate it.
Compared globals proved read-only keep their initializer at every visit.

The export uses the same source checks as induction. A static traversal
can follow infeasible paths, so after mapping at least one equality we
also check header arrivals in a fresh base walk at bound one. The prefix
only establishes arrival. The fixed point proves the equality across all
visits. Headers without a satisfiable arrival in that prefix get no
annotation. Neither an unavailable walk nor a missing source name changes
the proof. Runs without a witness skip collection and the extra walk.

## Validation

With LLVM 23.1.6, unreach-call, incremental BMC and k-induction, the
following tests each produced one loop invariant at both ILP32 and LP64.
The early proof handled all eight runs without multi-property mode.

| Test | Predicate |
| --- | --- |
| witness_global_safe | `s == 0ULL` |
| witness_scalar_global | `s == 0ULL` after resetting the initial 42 |
| reachability_scalar_calls | `phase == -1LL` |
| kinduction_invariant_load | `threshold == -3LL` |

ESBMC 8.8.0 with the [validation options](2026-12-15-empty-induction-validation.md)
injected all eight predicates and passed their base and step checks.
Changing the LP64 witness_global_safe equality to `s == 1ULL` failed the
base check. The merge, shadow, static-local and infeasible-arrival controls
all produced empty sets at both widths. The witness, reachability and
invariant-load CTest selection passed 253 tests and skipped one FUTURE test.

I repeated the [historical sample](2026-12-16-invariant-global-loads.md)
at indices 0, 5, 7, 33, 37, 42, 47, 53, 65, 68, 71, 76 and 85 on
SV-Benchmarks eb5dbd4c with the same Vereda options and YAML output.
All thirteen returned TRUE in 0.62 to 1.02 seconds each including
compilation, with a 60 second limit and 4,000 MiB address space.
All thirteen invariant sets stayed empty. For example, in ucb1400_core
the first declaration of ldv_mutex follows main, so an annotation using
that name at the main loop would not compile.

Follow-up issues: none

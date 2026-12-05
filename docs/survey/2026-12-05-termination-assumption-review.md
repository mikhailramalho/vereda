# Restrict assumption-based termination proofs

The review of #956 found that optimizing the proof copy could turn a
null store into an LLVM assumption and then prove an infinite loop
terminating. A full verifier reproduction now pins this failure on both
ILP32 and LP64: constrain an unsigned n to at most 100, store through null
when n is odd, then increment i by two until i equals n. Main reports
UNKNOWN; the original PR reported TRUE. The revised proof reports UNKNOWN,
including the forced n == 1 and no-store infinite-loop controls.

Only translated, exactly supported __VERIFIER_assume calls carry a fresh
per-copy origin token. Existing LLVM assumptions cannot supply one. The
proof copy is optimized only for a closed set of total integer SSA
operations; memory, division, dynamic shifts, explicit poison/undef and
unsupported calls retain the original analysis and walk. This restriction
also prevents an optimizer from consuming UB before the post-pass audit.
Poison-generating flags, call/function promises and non-debug metadata are
weakened only on the copy. Intrinsic declarations receive LLVM's canonical
attributes, including declarations not called before optimization.

Unprototyped, _Bool, long and defined-body __VERIFIER_assume forms remain
ordinary calls. They no longer cause a new pre-walk UNKNOWN. The former
termination_assume_unknown.c is renamed termination_assume_true.c to match
its intended successful proof.

The resumed build uses the restored LLVM 23.1.6 installation. Exact main
bf0c420e and the revised verifier pass 38 full CLI comparisons, including
both data models, the null-store counterexample, ordinary-call controls
and raw poison promises. Another 32 actual imported-source runs cover
terminating and unbounded programs on both binaries and data models.
Their obsolete test headers are bypassed; verifier execution is retained.
The focused termination tests pass. The full own suite selects 2087
tests: 2084 pass and three existing tests skip, with no failures in
105.06 seconds. Commands, output and expected verdicts
are retained in build/validation361/review956/main-comparison.json and
active-imported.json. Full-suite output is own-suite.log and the summary
is checks.json. No new performance matrix or performance claim is made.

The original survey's measurements describe the earlier implementation.
They do not validate this revised proof gate or change its correctness
requirements. Remaining timing attribution is tracked by #894.

Follow-up issues: #894.

CI exposed an LLVM API mismatch in the canonical-attribute calls:
Intrinsic::getAttributes requires the function type as its third argument.
Both call sites now pass that type explicitly. The restored SDK rebuild
and focused termination checks validate this compilation correction.

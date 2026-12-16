# Preserve executable violations before thread creation

The first finite SC milestone rejected sequential setup as soon as the module
contained a pthread_create reference. Aggregate locals alone therefore hid
bbuf's unconditional assertion, bzip2smp's first option-loop assertion, and
pfscan's missing-search-argument null access. These are executable failures
before a worker exists; their FALSE answers must survive conservative thread
admission.

On refusal, discard the entire SC state and query an independent sequential
prefix. Cut paths at spawn or unsupported pthread calls, retain paths that
never spawn, and forbid safety certification from the incomplete query.
Explicit loop-bound cuts are assumptions in this query, never property
violations. Incremental unwinding retains its existing bound-extension role.
The original SC admission, schedule completeness and TRUE obligations remain.

A pre-optimization marker preserves declared pthread storage extents when LLVM
lowers field addresses to byte offsets. Only unused default mutex and condition
initialization can precede the prefix
without a pthread model. Require a known live writable object of the declared
pthread storage type; refuse overlapping reinitialization. No later load,
atomic read or library observation may read those opaque initialized bytes;
disjoint scalar fields of an enclosing aggregate remain usable.
Unsupported operations cut their path instead of returning arbitrary values:
TLS return-value assertions otherwise produce spurious failures. Independent
solver state also prevents fresh reads in an abandoned SC construction from
manufacturing a counterexample.

The CI classifications and individual program arguments are recorded in
2026-12-16-concurrency-first-milestone.md. Imported program text and EXPECT
lines remain unchanged; only five original cases and two additional pre-spawn
bugs meet every expectation and become CORE. Correct verdicts with unmet
ESBMC diagnostics retain FUTURE, as do the lost-update programs whose imported
SUCCESSFUL expectation is incorrect. Both pfscan cases retain their existing
KNOWNBUG metadata and recover main's FALSE.

Native address/undefined-sanitizer replays use completed-worker schedules for
simple communication and mutex-protected per-access schedules for deep
alternation and lost updates. New regression cases cover setup, no-spawn
branches, solver isolation, TLS refusal and opaque lock storage. Pfscan is
justified from its preprocessed source: an option-only argument list reaches
strlen with the null argv sentinel before creation; the matching legacy native
sanitizer ABI is unavailable.

Follow-up issues: none

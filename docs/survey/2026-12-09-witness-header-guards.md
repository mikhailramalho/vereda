# Witness header guards read an empty arrival list

Recorded 2026-12-09.

Under `--k-induction` with a witness (`--property-file` turns it on), the
base walk records each loop header's arrival guard in `reachedHeaders`, so the
proof's invariants name only headers the base case reaches (#1174). Some runs
then ended with camada's "Dereferencing null sort handle" or "null expression
handle" abort, or a segfault, once the base walk resumed at the next bound
(#1229).

The issue blamed a guard term that outlived its solver, but nothing rolls the
base state's terms back: renewing keeps every term valid, and the walker
resumes over the same `Terms`. The cause was earlier. `region` calls `loop`
for every inner loop of a region, also one no path reaches: at bound 1 in the
reproducers the first inner loop is cut, so nothing arrives at the second.
`loop` then asked `anyGuard` for the header's guard, and `anyGuard` read
`arrivals[0]` of an empty `SmallVector`, its uninitialised inline storage. A
print in `loop` showed the empty list on every run; what the read gave varied,
so the crash came and went. A zero read stayed in the map until `lor` joined
it at the next bound, which aborted; other reads crashed at once or later. A
read that happened to give a stale guard could have let the witness claim a
header was reached when it was not.

`anyGuard` now starts from false and joins every arrival, so an empty list
gives false and a nonempty one the same term as before. That covers every
caller, including the one that decides whether to checkpoint an induction
loop's last iteration, which could also see an empty list. A false guard in
`reachedHeaders` is never satisfiable, so such a header gets no invariant.

`tests/vereda/kinduction_witness_resume_safe.c` (a shift register with two
inner loops, at -m32 and -m64) crashed in 4 of 6 runs before the fix and
passes every run after it; it runs natively under ASan and UBSan without
reaching `reach_error` (64-bit only: the 32-bit sanitizer runtime is not
installed). The `crash.c` reproducer and sv-benchmarks'
`array-programs/partial_mod_count_limited_3.c` and `_4.c` (ILP32) now verify
on every run.

The other state the witness keeps across bounds holds up: the trace is
truncated back to the checkpoint on resume, and each step's candidate evidence
is cleared with the step's state. Guards a checkpointed walk adds to
`reachedHeaders` after its checkpoint stay there when it resumes; they are
guards of real paths, and constraints added after the checkpoint discard it,
so they only repeat what the resumed walk adds again.

Follow-up issues: none.

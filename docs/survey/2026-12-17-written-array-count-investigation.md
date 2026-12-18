# Certified writer counts and observed reader prefixes

This change implements the writing-prefix and subsequent zero-count scan
part of #2053. It proves partial_mod_count_limited_base. The shifted-read
mapping in relax-2-2.i remains deferred under #2053; this is Part of #2053.

## Writer certificate

The supported predicate is equality to zero on whole integer elements of
8, 16, 32 or 64 bits. A candidate relates an integer header scalar to the
modular zero count of the initialized contiguous prefix [0,i). Its entry
must be empty with scalar zero. At a store exactly at the prefix end, add
the new predicate and extend the domain. At an overwrite within the domain,
subtract the old predicate and add the new one. Uninitialized old values
never contribute during expansion. Object, alignment, absence of holes,
address wrap, the next prefix end and scalar equality are checked.

All obligations use the existing candidate entry/back-edge machinery,
including a writer visited before another selected induction loop. A wrong
proposal is refuted and removed. A strict source guard on the scalar also
proposes its closed bound after a unit increment, through the same checked
candidate machinery. In the benchmark, count < 1 proposes 0 <= count <= 1.
This is not trusted from the guard: preservation must establish it, including
the branch that does not write a new zero. Counter-controlled writes execute
normally.

The certificate follows the immutable memory state. Guarded joins retain
only descriptors present on both arms and join their count and end terms.
An unregistered store drops all certificates, conservatively including
disjoint stores. Calls, havoc, bulk writes and array summaries drop them.
A fingerprint rejects certificates after other data/provenance changes;
ordinary loads refresh it after representation normalization. Store index
extensions are compared through their common header phi, rather than
requiring two equivalent extension instructions to be the same instruction.

## Reader relation

A read-only reader is matched as a zero-test diamond that increments one
header accumulator by one. Its address is a single whole-element GEP with
an invariant base and an index recurrence starting at zero with unit step.
The accumulator's update may be observed by checks. Other branches must
leave to violation blocks, and the existing effect audit still applies.

The summary requires a certificate for the identical memory version, base,
element type, count width and complete byte domain. Solver side conditions
check the certificate's validity, domain equality and that its size fits
both the count width and the pointer span. The domain must also fit the
index's nonnegative signed range: both signed and unsigned index extensions
then implement the same mapping. A refused side condition keeps ordinary
execution; source names alone never identify the domain.

Because the domain size fits the count width, the modular certificate T is
the exact nonnegative cardinality. At a fresh representative iteration,
introduce a partial count S. Load the original element at that iteration
and compute its zero predicate P. Every actual prefix satisfies S + P <= T.
Encode this relation one bit wider than the count so wrap cannot satisfy it.
Walk the original body, including its accumulator update and checks, under
that bound. The exit count is exactly T; the initial reader count must be
zero. This is the finite predicate-sum relation, not an assumption of the
reader's assertion. A false assertion remains satisfiable in the step and
can only become FAILED through the reachable base case.

The representative walk uses the existing read-only fold path. As before,
its totals are proof-only abstractions, never reachable executions. Writer
certificate obligations remain part of the same step: a refuted writer
candidate forces a retry without its certificate and without this reader
bound. Summarized assertion calls do not export a certificate to later code.

## Results

Using ILP32, unreach-call, incremental BMC and k-induction, main ce445bb60
still times out on partial_mod_count_limited_base at 60 seconds. The first
reader-enabled measurement proves it at induction bound 1 in about 0.3 s
wall time (0.057 s reported verifier time). These local times are guides,
not BenchExec CPU-time measurements. The final rerun returns SUCCESSFUL in 0.501 s wall time.

The rewritten array_ghost_count_safe uses a nondeterministic size up to
100000, a divisor, a count-controlled writer and an assertion inside the
recount. Main gives UNKNOWN at bound 8. The final verifier proves it at bound 1 in both data models. Its FALSE twin lowers the assertion's permitted count and
remains FAILED. Native ASan+UBSan runs cover sizes 0, 1, 4 and 100000 with
divisors 0, 1 and UINT_MAX: safe runs return zero; the false twin reaches
its explicit trap for size 4 or 100000 with divisor 1. Leak detection is
disabled because LeakSanitizer could not trace the process.

The memory test checks store deltas, joins, holes and invalidation. The
alias FALSE regression explicitly loses its candidate and remains FAILED.
The CTest regex selects 2932 tests: 2497 passed, 434 were skipped,
and source_invariants hit its 60-second limit. That unit passed in 38.10 s
when rerun alone; it also timed out in the earlier unchanged-main parallel
run. There were no assertion/verdict failures. Both data models prove the
new safe test and fail its false twin.
The reader extension is well below 400 additional lines.

Follow-up issues: none

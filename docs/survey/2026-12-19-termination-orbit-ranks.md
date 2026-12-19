# Modular orbit ranks for guarded loops

## A block of steps as a single translation

A loop can change a counter in both directions and still have a finite
distance to its exit. Compute the affine map on the dependency closure
of the tested header phi, at the original integer width. The map uses
only additions, subtractions, constant products and constant in-range
left shifts. The unique backedge supplies the simultaneous update.
Repeated squaring gives the update over blocks of 1, 2, 4, ... iterations.
A search budget limits coefficient operations. Exhaustion gives no proof.

When one such block translates the tested coordinate by a constant d,
the values at block boundaries visit one residue class modulo
gcd(d, 2^w). A circular exit interval of at least this length intersects
every class. An infinite execution would cross arbitrarily many block
boundaries, including the first one in the exit interval, a contradiction.
If a block already exits, no assumption about the rest of it is needed.
Enclosed loops and calls retain their separate termination obligations.

In 4NestedWith3Variables the two step coordinates rotate and scale.
With M the rotation matrix, I + M has entries divisible by four and
M is identity modulo two. In the matrix sum of the first 2^31 powers,
the first doubling gives a factor four and each remaining doubling
gives another factor two. Hence the accumulated rotation contributes
zero modulo 2^32 and the constant -1 per iteration flips the top bit.
This proves termination even without initial magnitude restrictions.

## Other ways of reaching an exit

An odd increment visits every residue. For polynomial guards, substitute
a candidate index into the existing known-bits evaluator while leaving
other inputs arbitrary. If the resulting range cannot satisfy the
continuation test, the counter has a fixed exit point. The search tries
zero and each power of two. It makes no monotonicity assumption about
squares or cubes. In cohencu1 and cohencu2 the unrestricted limit can
be INT_MAX. Every signed result then satisfies the guard under modular
arithmetic, so the integer benchmark labels cannot justify TRUE here.

The same argument applies to indexed byte scans with a full-width
index and a stable sentinel. Reuse the existing caller and clobber checks.
An intervening no-argument nondeterministic scalar builtin cannot modify
that sentinel.

For a counter held through a global pointer, check a fresh stack object
published in the entry preheader. Audit stores after publication and
through direct straight-line helpers. At control joins require all
incoming paths to agree on the accumulated modular displacement. A
backedge with a nonzero displacement then admits the same residue-class
test. An update that can be skipped or a possible pointer rebind defeats
the proof.

## Paired runs

Compared LLVM 23.1.6 Release builds against 28ad96055, with SV-Benchmarks
eb5dbd4c217. Combined the 363 expected-TRUE termination timeouts in
BenchExec run 50484337060 with the earlier 374-task ranking screen
(termination-crafted, termination-crafted-lit, termination-memory-alloca,
termination-15, termination-nla, termination-dietlibc and array-memsafety).
Used the YAML input and data model, `--property termination --max-k-step 1`,
six seconds and 4 GiB per run.

Seven of 550 tasks changed from UNKNOWN to expected TRUE. All seven
were nightly timeouts and all seven proved again without the bound cap.

- termination-crafted/4NestedWith3Variables-1
- termination-memory-alloca/HarrisLalNoriRajamani-2010SAS-Fig3-alloca
- termination-memory-alloca/cstrchr-alloca-1
- array-memsafety/cstrchr-alloca-2
- termination-dietlibc/skip_to
- termination-dietlibc/strchr_short
- termination-dietlibc/strrchr_short

There were 176 unchanged proofs, 17 unchanged FALSE_TERMINATION answers,
321 unchanged UNKNOWN answers and 28 paired timeouts. Eleven uthash
pairs with frontend errors were rerun in an isolated temporary directory
and count among the unchanged UNKNOWN results. One additional task,
knuth-nosqrt-both-t, went from UNKNOWN to timeout at six seconds and
gave UNKNOWN in both builds at a 30-second cap. Timings varied under load.

Follow-up issues: #2247

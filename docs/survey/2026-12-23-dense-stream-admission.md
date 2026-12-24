# Dense array writes through the affine stream proof

The walker used to propose dense tiles twice. The separate tile proof
sorted offsets sampled at iteration zero and queried guards and addresses
in lane order. The general stream proof already checks the actual address
of every enabled store, all stores to the output, the isolation of integer
self-copies and the presence of a replacement or a pure copy at each
iteration of a complete stream.

Use the latter proof once. A permutation of aligned constant starts, with
positive stride equal to the group size, selects the existing compact
encoding. The permutation alone cannot admit a summary. A copy-only lane
still follows its orbit backwards to the last replacement where one exists.
An entire copy-only orbit keeps the incoming data. The new test exercises
both outcomes after two physical address wraps, using the verifier's
modular addresses under unreach-call. As with tile_preserve_wrap_false,
this does not claim that out-of-bounds array indexing is defined in C.

Keep the frontier and opposing proofs. A trial that asked the one-cell
frame question before considering streams slowed the mbpr5 walk from
2.76 to 5.31 seconds. When one object has distinct proposed starts, try
streams first and clear partial plan state on failure. For unresolved
stationary writes, test their concrete offsets as potential witnesses to
missing coverage before solving the universal question. A failed check
rejects that candidate set. All successful admissions still need the
full proof.

## Validation

Compared GCC Release builds against 4edd7be7c on CPUs 0 to 9. The fixed
bound experiment ran the 95 array-invariants rows with each task's property
and architecture, --unwind 1 and a 20 second measurement limit.
Both builds returned 74 expected verdicts and 21 unwinding failures,
including all pr, mbpr and pnr tasks among the expected results.

At both pointer widths generated 2, 3, 4, 5, 6, 7, 8 and 15 lane groups
over 16, 32 and 64 bit elements, with direct, branched, identity,
guard-specialised, overwritten and nonzero-start stores. All 288 runs
summarised at unwind 1 and agreed with explicit unrolling. The 42 small
guard, alias and wrap controls from the stream study also agreed with
explicit unrolling. Of these, 34 summarised at unwind 1 and the same
eight required fallback. All eight physical wrap probes retained their
expected verdicts.

For a separate synthetic case, write the first lane of a three-lane
group at a fixed cell on iteration one, with all other iterations
advancing and the two remaining lanes copying themselves. At 64 bits
with 16-bit cells, a trip count of floor(2^63 / 3) + 1 and unwind 1,
both versions rejected the summary. The original walk took 4.50 seconds,
a trial without the concrete offset check exceeded 45 seconds, and the
final walk took 0.013 seconds. This case exercises fallback cost only.

A separate paired incremental run used k-induction, step two, unlimited
steps, 4 GiB per process and 60 seconds per task for measurement. Both
builds solved the same 91 of 95 rows. The three array_init_var_plus_ind
variants and array_tiling_poly6 timed out on both.

At unwind 1, mbpr3, mbpr5, pnr3 and pnr5 emitted byte-identical final
SMT queries. Initial timing pairs under concurrent regression load varied,
so each case was repeated on a fixed core, alternating build order over
three pairs. Median wall seconds on the base and the change were
1.41 and 1.41, 3.71 and 3.71, 9.42 and 9.52, and 7.42 and 7.42 respectively.
The focused CTest selection passed 920 tests with 120 skips, including
the native provenance check among the passes.

Follow-up issues: none

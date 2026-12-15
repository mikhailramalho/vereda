# Congruent read-only array folds

Issue #1737 is separate from the affine reductions over proved fills in
#1736. A pointwise array invariant describes one element. It cannot name a
sum of arbitrary shorts or relate the counts of two independent scans.
The 2026-12-12 array-induction survey identifies these as different proof
obligations, including zero_sum4, zero_sum5, relax-2-2 and
partial_mod_count_limited_base.

## Smallest implemented mechanism

A proof-only summary now recognises a read-only, counted loop with one
integer header accumulator updated by wrapping addition or subtraction.
The accumulator may feed only its update and loop-exit values. The update
may feed only the header accumulator. Every body block branches
unconditionally, there are no calls or writes, and SCEV supplies the trip
count and the other header values. Updates with signed or unsigned no-wrap
flags are refused. Unsupported expressions retain the ordinary proof path.

Evaluate the addend at a fresh, unrestricted iteration index over the
entry memory snapshot. Temporarily bind the other header phis to their
SCEV values at that index, build the deterministic integer expression, and
restore the encoder bindings and facts afterwards. Loads use that
snapshot, including its known cells and separate object arrays. The key
is the resulting term together with the trip-count term. Neither a source
variable name nor a load's syntax is evidence of array stability.

For a width w, this denotes the finite sequence E(0), ..., E(n-1).
Introduce an unconstrained w-bit total T for its modular sum. Reuse T
only for the identical encoded sequence and identical trip count. Replace
the exit accumulator by entry+T or entry-T modulo 2^w, with T=0 for zero
trips. Different keys may have equal actual sums; giving them unrelated
symbols only loses precision. Equal keys necessarily have equal sums.
No commutativity assumption about memory writes is used.

This abstraction needs neither quantified recursive axioms nor a symbolic
closed form for arbitrary elements. It proves cancellation between repeated
unsigned scans and equality of two independently accumulated predicate
counts. Predicates are ordinary deterministic expressions, including
integer comparisons and selects. It does not infer any element's value.

## Soundness boundary

The fresh total overapproximates the actual finite sum. Use it only in the
inductive safety walk under unreach-call. The reachable base walk keeps its
existing semantics, and SAT from a proof walk cannot produce FAILED.
The representative iteration still walks the original body and its loads.
The accumulator is unobservable inside that body, so its representative
value cannot affect a check, address or branch. Refusing no-wrap updates
also avoids changing overflow and poison obligations.

The selected sequential induction loop must leave prefix-assumption mode
before walking its representative iteration and suffix. Otherwise an
assertion after the selected loop would become a hypothesis. The mutation
twins caught this integration error during development. The final summary
uses the same obligation mode as an ordinary selected induction loop.
Candidates whose header visits are skipped remain unchecked candidates;
no scalar candidate evidence is silently exported from a summary.

A store through an alias changes the loaded snapshot expression. A changed
bound, predicate, extension or accumulator width changes the key. A loop
that reads its accumulator in a branch, a memory address, another update
or a check cannot use this summary. Calls, conditional control flow,
non-simple loads, nondeterminism and writes are refused conservatively.
The shared symbols have encoder-fresh identities, including across walk
retries; retained expression identity is not a reason to retain old
solver assumptions.

## Validation

The four new regression sources each run at -m32 and -m64 under the
unreach-call property. Both safe cases change from UNKNOWN on the requested
main binary to SUCCESSFUL at induction bound 1. One sums arbitrary unsigned
values and subtracts the second scan. The other independently counts zeros
in two scans and compares the totals. Their mutation twins both remain
FAILED at bound 2; they caught the prefix-assumption mode integration
error before this result was accepted. The sum twin writes through an alias.

All four compile with AddressSanitizer and UndefinedBehaviorSanitizer in
both machine models. Native 64-bit runs agree: safe cases return zero and
twins reach their explicit trap, without a sanitizer diagnostic. The safe
runs include unsigned wrap and zero trips. Native 32-bit runs are blocked
by the sandbox's SIGSYS, even with the installed 32-bit sanitizer runtime.
Clang 23 lacks that runtime, so the 32-bit sanitizer builds use Clang 21.
Leak detection is disabled because LeakSanitizer requires sandbox-forbidden
ptrace; address and undefined-behaviour instrumentation remain enabled.
The 32-bit ASan+UBSan binaries also agree with both verdicts under
QEMU user-mode emulation, without sanitizer diagnostics. No successful
native 32-bit result is claimed.

Reconstructed and ran the complete original 60-task draw, not just the
four tasks mentioned above. Its ordered YAML-path SHA-256 is
f25fe6f76d5ee90d56e436964388b647cd2790469b0789fb88a42e9aa924cad2,
matching the earlier survey. Use Clang 23, -m32, unreach-call, incremental
BMC, k-induction and max-k-step 1, with two processes at most, an 8 GiB
address-space limit and a 30-second kill guard per process. All runs
completed. These are verdict checks, not performance measurements.

| Binary | SUCCESSFUL | FAILED | UNKNOWN |
|---|---:|---:|---:|
| Requested cached main | 3 | 1 | 56 |
| This change | 6 | 1 | 53 |

The three new proofs are zero_sum4, zero_sum5 and zero_sum_const1. Every
answer agrees with the YAML and every earlier answer is retained. The
remaining 57 verdicts are unchanged. The writer-count and deletion examples
remain UNKNOWN; they need the next mechanism described below.

The requested ctest parity passes reached their 295-second guards after
1320/3254 and 1588/3254 completions respectively. The first had one native
ASan harness failure because an outer address-space cap was applied in
error; that test passes when rerun without the outer cap. The second had
no failures. The existing summary-specific group completed 195/197
configurations with 104 passes and 91 skips; its two unfinished
configurations are the FUTURE nested-accumulator example. The final new-test group completes with 8/8 passing. The full label
is not claimed to pass. Detailed counts and logs are recorded in REPORT.md.

## Remaining designs

The ordinary front end already strips poison-generating flags before
analysis, so the unreach-call graph can represent signed-source additions
as modular operations too. This change neither strips those flags nor
changes that policy. It refuses any remaining no-wrap update and any
explicit overflow check that observes the accumulator. For zero_sum4 and
zero_sum5 the source sums also fit signed long long: the positive short
length is at most 32767, each short has magnitude at most 32768, and each
addition pass starts at zero after cancellation. The source executions
therefore do not depend on signed wrap. zero_sum_const1 similarly bounds
its unit sum below 100000. Fold summaries that retain explicit overflow
checks need bounds on every partial total and a separate proof of those
checks; they are deferred.

partial_mod_count_limited_base counts while writing the array and then
counts its final zeros. Read-only congruence alone cannot connect those
snapshots. Track a ghost modular predicate count with each immutable array
version, updating it at a store by subtracting the old predicate and
adding the new predicate. Prove that the writer's scalar count equals
this ghost count on entry and every back edge. The old element must be
initialised or excluded from the counted domain; a partial store needs
byte-accurate predicate reconstruction. Start with whole integer elements
and checked expanding domains. Unknown aliasing must invalidate or update
every potentially affected relation. relax-2-2 additionally needs a
checked deletion mapping and its count delta.

Reversed scans and multidimensional diagonal cancellation require a
bijection of index domains with proved bounds and fixed-point handling.
They must not share a fold merely because two source expressions appear
to traverse the same array. This change requires identical sequence terms
and does not yet discover permutations.

Follow-up issues: fold summaries retaining explicit overflow checks with checked partial-total bounds; predicate-count transfer through writing scans and deletion; proved reversed and multidimensional index bijections; native 32-bit sanitizer execution outside this sandbox.

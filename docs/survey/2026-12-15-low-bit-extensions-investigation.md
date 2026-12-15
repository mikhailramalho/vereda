# Low-bit extension proofs and odd recurrence entries (#1791)

The issue describes `lowBitsZero` from #1760, but that function is absent
from this checkout. Commit `0baa31ec2` introduced it. Commit `4771abea6`
removed it together with `markDisjointOrs` and the coupled accumulator
summary consumer. The removal is also recorded by #1833 and
[the removal survey](2026-12-14-remove-shape-code.md). The existing bitwise
accumulator twins are now FUTURE tests. Their fixed unwind failures are
therefore not evidence of an extension-transfer defect in current code.

This is an investigation deliverable because the cause differs from the
issue's starting point. No removed summary or IR flag inference is restored.
The existing stripping of input and model disjoint flags and the encoder's
independent known-bits proof remain in place. There is no current per-OR
low-bit search to optimise. No performance measurements were made.

## The historical proof and exact cast rule

The historical worklist demanded that the lowest `n` bits of a value be
zero. Constants discharged the demand, phis required every incoming edge,
add/sub/or/xor required both operands, and an in-range constant left shift
reduced the demand. Every other instruction, including zext and sext,
refused the proof. This was a loss of answers, not an unsound acceptance.

For either extension from width `w`, demand `min(n, w)` zero bits on the
source. If `n <= w`, these are precisely the unchanged low bits. If `n > w`,
all source bits must be zero; its sign bit is then zero as well, so both
extensions are entirely zero. This handles demands crossing the source
width without assuming that sign extension supplies zero high bits. Trunc
can forward a demand within its result width. These rules use bitvector
identities and need neither signed no-wrap assumptions nor bounds on the
number of iterations.

Inductive cycles need every entry and every backedge checked. Starting an
otherwise even-step recurrence at an odd value invalidates its one-bit
zero fact. An even inner step does not help when an outer backedge adds an
odd value. A visited node is not a completed proof that may be cached and
reused after another obligation has failed.

## Design for a future general consumer

Rather than restore the removed accumulator-specific flag pass, put reusable
low-bit facts in a function-level integer SSA analysis when a current
consumer needs them. Represent a fact by a zero-prefix length between zero
and the value's bit width. Initialise supported definitions to their full
width, seed constants with their trailing-zero count, and seed unsupported
producers (including nondeterministic inputs, undef and poison) with zero.
Propagate decreases through users until a worklist reaches a fixed point:

* Phis, addition, subtraction, OR and XOR take the minimum operand fact.
* A constant in-range left shift adds its shift count, capped at the width.
* A truncation caps the source fact at the result width.
* Either extension keeps a partial source fact. If the source fact reaches
  its full width, the extension's fact reaches its full result width.

The transfers are sufficient proofs of divisibility; they need not discover
every cancellation or correlation. Refusing unsupported operations remains
sound. Every update decreases a bounded integer, so termination does not
need a heuristic cutoff or time switch. A cycle with an odd entry or update
receives zero through the relevant phi and loses the invalid fact. A first
dynamic violation would require an earlier violating operand, which proves
soundness of the cyclic invariant, including arithmetic wraparound.

A single immutable result per prepared function lets all OR queries share
facts. Invalidation is required after IR mutation. Each SSA value can lose
at most its width in facts; reverse-use propagation avoids restarting an
entire graph search for each candidate. This is a design bound, not a
performance claim. Any future flag consumer must still require disjoint
masks on both operands, and must not trust input poison flags. The encoder
must retain its own proof requirements. This analysis alone does not
restore the removed nested accumulator answers; that would require a
separate, general consumer and its correctness argument.

## Regression coverage

Three bounded C pairs use the unreach-call property, defined `reach_error`,
and only verifier nondeterminism as symbolic input. Every pair has RUN lines
at both word widths and a false twin that reverses its assertion.

| Pair | Property checked | Consequence of treating overlapping OR as addition |
| --- | --- | --- |
| `low_bits_extensions` | Zero-extended wrapping unsigned short and sign-extended signed short, shifted left once, have disjoint low field 3 | The exact arithmetic reference agrees only with the legitimate disjoint identity |
| `low_bits_odd_entry` | An odd entry with step two has sum `24*entry + 276` | Addition increases the sum by 24 and reverses both assertions |
| `low_bits_odd_outer_step` | Even inner steps with an odd outer update have sum `24*entry + 324` | Addition increases the sum by 12 and reverses both assertions |

These tests exercise current bounded bitvector semantics; they do not claim
to cover a removed proof routine. Future analysis tests must additionally
inspect the facts on nested header phis and require refusal for each odd
case. Direct IR unit tests should cover source-width-crossing extension
demands, negative sign extensions, zero sources, truncations, unsupported
producers, and shared subgraphs after a failed proof.

The LLVM 23 build passed. The comparison sample contained 60 tasks and 108
runs per binary against main `7f8bbd88a`: 14 SUCCESSFUL, 89 FAILED and two
UNKNOWN verdicts per binary, with no changes. Existing fixed-unwind summary
failures are not false claims about the user property. One additional run
only dumps IR, and two solver runs per binary timed out, so those runs do
not establish preservation of answers. Retrying those two widths alone on
each binary again reached the same safety timeout without a verdict. All twelve new runs gave the expected
verdicts on both binaries, and all twelve passed under ctest.

Both requested vereda-label halves reached their 295-second outer limit.
Each completed 3,275 of 3,276 cases. The first logged 3,162 passes, 112 skips
and one failure; the second 3,164 passes, 110 skips and one failure. Their
pending cases were the two widths of `summary_count_accumulator` with
unwind two. No final ctest summary was printed. The two completed failures,
`guarded_witness` and `source_invariants`, came from applying the inherited
address-space limit to their native ASan probes. Both passed when rerun
with native probes uncapped and verifier children still limited.

Clang 21 compiled every new C file with ASan+UBSan at both widths; the local
LLVM 23 distribution lacks i386 sanitizer archives. All six native 64-bit
runs matched their safe/false expectations without sanitizer diagnostics.
The six native i386 runs were blocked by SIGSYS before execution, including
an unsanitized trivial control. Native 32-bit sanitizer validation remains
unverified in this sandbox. No emulated run is counted as native validation.

Follow-up issues: implement reusable low-bit SSA facts when a general consumer needs them; add direct proof-fact tests for cast widths and cyclic refusal; recover nested accumulator answers through a general mechanism rather than restoring the removed shape summary.

# Keep induction when a sum tells the step nothing

The [guarded accumulator experiment](2026-12-25-guarded-accumulators.md)
lost proofs by replacing the selected loop with a fresh total. Knowing that
the update adds a term independent of the accumulator does not by itself
constrain that total. It also costs the step its header invariant checks.

The walker now asks what fact it has about the sum. An exact ghost sum, a
proved relation to an earlier fold, or the bounds from checked arithmetic
still justify using the summary. Without any of them the loop under proof
takes its ordinary transition, including its usual candidate checks. A
preceding loop can still name its unknown total, since a later fold can
share or cancel that name. The change introduces no assumptions about what
holds on exit and does not change the base walk.

The decision belongs to the selected invocation. Applying it to every
loop after the selected header also skipped the summaries in the suffix
of a call, changing the proof method of kinduction_constant_calls_safe.
Passing the selection from the walker retains the complete base proof
there and the same treatment of other invocations of that function.

## Comparison

Compared with 4c656bc3e, using GCC Release builds, the SV-COMP wrapper,
ILP32 and incremental k-induction on the 11 mono-crafted inputs. The local
measurement limit was 12 CPU seconds per run. Times below include the
front end and are elapsed seconds under shared load.

| Task | Before | After |
| --- | ---: | ---: |
| mono-crafted_9 | 5.22 | 0.35 |
| mono-crafted_10 | timeout | 0.32 |
| mono-crafted_12 | timeout | 0.32 |
| sum01_bug02 (no-overflow) | 0.22 | 0.22 |
| partial_mod_count_limited_base | 0.47 | 0.49 |

The three recovered induction proofs close at bound one. The other eight
mono-crafted tasks retained four completed base proofs and four timeouts.
The array parity regression proves at bound one on both widths. Its unsafe
twin allows an odd update after the first iteration and fails in the base.
The guarded cancellation and ghost-sum tests retain their proofs.

Follow-up issues: none

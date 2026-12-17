# Overlapping SC accesses (#1556)

The collector emits consecutive byte records for one memory instruction.
They share its guard and clock, including both sides of a read-modify-write.
Each address combines object and offset, and each value includes provenance.
The SC backend used to abandon coalescing across the ledger as soon as it
encountered a partial overlap.

For concrete addresses, mark the first and last byte of every access before
combining any records. Cut before each marked start and after each marked
end, even when the access that introduced a cut is disabled. Within a span
every potential writer covers every byte. Its clock and guard therefore
give the same last writer for the whole span, or all bytes come from
initialization. Concatenate the initial, observed and written values in
the same order. For symbolic addresses retain individual byte choices.

A word and a half-word touching its upper or lower half now use two spans
for the word and one for the half-word. Each span has its own source choice.
The instruction keeps one clock across spans, so all observations precede
the same update and another thread cannot interleave between its bytes.
The mixed-width regressions check the old values and final word of a
half-word exchange competing with a full-word XOR.

Follow-up issues: none

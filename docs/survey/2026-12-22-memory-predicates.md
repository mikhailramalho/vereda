# Smaller pointer, lifetime and byte predicates

## Decisions

Equality of a pointer with itself is true. For other pointers, only an object selector that can contain zero or the garbage tag needs the corresponding outside-address test. Unknown provenance still takes the general path. The independent observed-boundary rule still compares physical addresses so a one-past pointer may equal another object's start. The guard builder recognizes either operand of a negated disjunction as a contradiction in conjunction, inspecting only the top nodes.

A write that may end a lifetime marks every candidate, including heap objects when address reuse is disabled. The mark only grows during an object's existence. A join can therefore use it on either arm, and a speculative mark left on an older object after rollback costs only an extra test. New allocations start with a clear mark even if an ID was rolled back. This flag is separate from the rules for reusing an address.

The state also remembers which lifetime array the summary covers. The all-live initial array qualifies. An unresolved death store or arbitrary replacement array falls back to the original array read. A join preserves coverage only if both input arrays qualify. The ID bound remains in force. Known candidates use the existing object-set predicate, which can exclude the smaller complement only for a complete set. Stack names collected by earlier checks do not enter a later check.

Power-of-two alignment tests compare the low bits with zero. Other masks retain their original test. Filling a byte array with a repeated value and reading a runtime pointer byte now use the same little-endian byte selection. Power-of-two byte counts use a narrow index, and other sizes use a remainder. A symbolic byte of a runtime word no longer requires a variable shift of that word.

## Measurements

Release builds of 99704ec3d and the change used LLVM 23.1.6, Camada 0.27 and Bitwuzla 0.11.1 on CPUs 10 through 19. The controls below ran through the same front end with explicit binaries and Clang. Each pair of instruction counts comes from perf stat with instructions:u in base, changed, changed, base order. Counts include the front end.

| Successful control | Width | Base, billion instructions | Changed, billion instructions |
|---|---|---|---|
| Pointer choice | 32 | 1.057, 1.057 | 1.043, 1.039 |
| Pointer choice | 64 | 2.780, 2.774 | 1.081, 1.073 |
| Heap lifetime | 32 | 0.755, 0.755 | 0.729, 0.729 |
| Heap lifetime | 64 | 1.940, 1.939 | 0.722, 0.723 |
| mem_roundtrip_table_safe | 32 | 7.264, 7.265 | 7.691, 7.691 |
| mem_roundtrip_table_safe | 64 | 23.533, 23.534 | 21.783, 21.783 |

The pointer control declares 512 distinct static arrays of 16 ints and a separate static int. An arbitrary unsigned index masked by seven selects the same position in each array. Start with a pointer into the first array and emit 511 independent conditional reassignments using nondeterministic unsigned guards. Assert that the final pointer differs from the address of the separate int. At 64 bits peak RSS fell from 158,080 and 157,588 KiB to 52,652 and 53,864 KiB. Enabling only the equality change gave 1.071 billion instructions, compared with 2.777 billion on base.

The heap control uses --force-malloc-success. Emit 512 individual malloc calls for ints, initialize each with its ordinal and use the same chain of choices over the second half. Free the selected pointer and assert every value in the first half. With 128 allocations at 64 bits, the build without lifetime and membership changes took 498 million instructions and adding those changes reduced it to 355 million.

These gains depend on the program and width. The 32-bit table test cost about 6% more instructions and the 64-bit version about 7% fewer. The argv_extent_safe and mem_nested_pointer_choice_loop controls changed by less than 1% at either width.

## Regression checks

The repository test harness ran the same RUN lines on both binaries with a 4,096 MiB address-space limit. Wall times are seconds.

| Test | Base | Changed | Both verdicts |
|---|---:|---:|---|
| esbmc/32_floppy run 1 | 41.88 | 41.38 | FAILED |
| esbmc/32_floppy run 2 | 68.50 | 67.59 | FAILED |
| vereda/return_address run 1 | 6.24 | 6.24 | SUCCESSFUL |
| vereda/return_address run 2 | 69.72 | 74.62 | SUCCESSFUL |

The second return_address solve took 69.55 and 74.43 seconds. A separate build omitting the alignment change took 68.73 seconds. With relative input paths in a direct invocation the same RUN flags took 31.88 and 31.72 user seconds. The changed encoding affects solve order, and the wall measurements include other host activity.

The focused CTest run had 996 passes and nine existing skips. After moving the history flags next to their associated lifetime stores, all 437 memory, guard, history, havoc and selected induction checks passed. New checks exercise both pointer widths, an arbitrary initial death array and its join with a tracked state, a speculative lifetime ending before rollback, equality without publication of a layout, alignment against full-width masks and a symbolic runtime byte against the shift specification.

Follow-up issues: none

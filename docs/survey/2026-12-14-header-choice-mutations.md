# Testing pointer choices at induction headers

For #1806 the walker and write analysis now classify memcmp, bcmp,
memchr and strlen through the same IR helper. A definition without debug
information can have its result supplied by the walker, so its return
instructions alone cannot bound the possible targets.

The first tests reached their errors even with the guards removed.
Counting two consecutive visits to the second pointer exposes a lost
choice. An array slot keeps the load in memory through IR preparation.
Checking several iterations after a write makes the proof depend on
what the header remembers about the store or the callee return.

At both widths, check_guard_mutation.py caught collapse-phi-choice,
omit-slot-target, ignore-return-roots and the existing single-phi-origin.
Each changed FAILED to SUCCESSFUL. GCC with ASan and UBSan confirmed
the three new mutation targets reach their errors at both widths, using
one for every nondeterministic choice in the pointer test.

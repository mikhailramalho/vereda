# Share LOCK validation for per-CPU byte stores

The per-CPU register recognizer kept a second LOCK flag while #946 was
separate. With the common gate integrated, that flag and check are removed.
The normalizer still records byte-register modifiers; LOCK legality is
checked once, against the instruction it actually modifies.

The combined branch passes 81 assembly tests and 2099 own tests, with three
existing skips. This is a correctness check, not a performance claim.
Merge #946 first; #943 includes that prerequisite until it lands.

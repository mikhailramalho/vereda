# Additional bounded remainder twins

The additional tests keep native execution defined while exercising writes to
pointer-bearing objects and a delayed global effect. Complementary assertions
ensure each family has both a positive proof and a reachable violation. Four
configurations per binary cover both machine widths and proof modes; a separate
termination matrix checks that bounded loops remain provable.

The detailed results and coverage limitations are recorded in
[the adversarial review](2026-12-16-remainder-adversarial-review.md#three-additional-twin-families).
No wrong verdict was observed and the walker is unchanged. Generic external-call
closure and dereferencing indeterminate pointer values are not discharged by
these defined native programs. This is additional regression coverage, not a
complete soundness sign-off.

Follow-up issues: none

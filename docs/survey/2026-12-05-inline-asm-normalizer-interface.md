# Keep normalizer printing details optional

Review follow-up for #943, integrating with #942. The register-byte change
added a required printing-details reference to the internal normalizer.
The independently based LOCK validator calls the existing two-argument
interface. Each branch built by itself, but combining them would break the
caller's signature.

The printing-details parameter is now an optional pointer, defaulting to
null. The byte-register caller explicitly requests details. Callers that
only need normalized instructions and width retain the two-argument form;
no unused sidecar is constructed and no modifiers are recorded for them.
The existing normalization and byte-register gates are unchanged.

The exact measured #943 binary at
`edc4559b613f0983ace85edc91c5d44b42c39967` and its models were preserved.
All 18 historical prepared IR modules are identical to that version after
removing the driver prelude and temporary ModuleID. This is IR identity,
not a fresh timing claim for the interface revision. The original measured
screen remains documented separately.

Local validation used CPUs 30-39 and at most eight workers. All 20 focused
configurations passed in 1.58 seconds. The full Vereda selection contained
1982 tests: 1981 passed and one existing test was skipped, in 123.33 seconds.
An unpublished isolated combination with #942 also built successfully and
passed all 50 selected LOCK, byte-register, kernel-atomic and partial-width
configurations in 2.51 seconds. This exercises the two-argument caller and
the caller that requests printing details in one binary.

Follow-up issues: none; #942 supplies the two-argument integration caller.

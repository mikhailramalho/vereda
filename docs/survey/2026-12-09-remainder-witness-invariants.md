# Remainder invariants in correctness witnesses

Issue #1276 concerns source expressions exported from induction candidates.
The walker checked a wrapping unsigned sum modulo a constant, but the exporter
omitted the remainder and could print `i == 0` for `i % 3 == 0`.

A loop that adds either 3 or 6 and checks its residue after exiting reproduces
this on main at both data models, with signed and unsigned source variables.
All four runs prove TRUE using the remainder candidate. Native evaluation of
the emitted equality fails at the reachable values 3 and 6.

The exporter now narrows the unsigned sum to its original width before taking
the unsigned remainder, then tests range membership. Modular candidates bypass
the direct-variable shortcut. Zero and wrong-width moduli are rejected.
Ordinary candidates keep their existing expressions; walking is unchanged.

Validation: the own suite has 3,707 passes and five existing skips, with no
failures. All 70 witness tests pass. A semantic unit compiles and runs
3,072 exported C predicates against independent APInt evaluations across 8-,
16-, 32- and 64-bit widths, signed and unsigned variables, wrapping linear sums,
wrapped ranges and three moduli. It also checks malformed moduli and ordinary
expression spelling. Eight native executions of the corrected witness pass;
eight ordinary witness controls retain identical expressions and verdicts.

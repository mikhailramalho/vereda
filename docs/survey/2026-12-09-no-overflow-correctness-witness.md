# TRUE no-overflow correctness witnesses

This is the TRUE-only part of #1088. Main gives TRUE for bounded safe arithmetic
but writes no requested witness.

The writer now accepts a specification enum whose default keeps unreach-call
unchanged. TRUE no-overflow results emit a format-2.0 invariant set with
`G ! overflow` and empty annotations. No new candidate-export path is enabled.
Property-file runs request the witness automatically. UNKNOWN, insufficient
unwinding and disabled unwinding assertions still produce no correctness file.

FALSE no-overflow remains unsupported and says why. LLVM points at an operator,
but the target must begin the containing full expression or statement. No
location is guessed or violation file written. Follow-up #1288 tracks that
mapping; #1088 remains open.

Actual files for both data models and a custom entry pass the official 2.0
schema and current WitnessLint, including source-hash checks. This is format
validation, not semantic witness confirmation. The API test verifies that
no-overflow drops supplied annotations while unreach-call retains them.

The full own run plus rerun of two updated output expectations has 3,712 passes
and five existing skips. All 71 related witness/frontend checks pass, including
16 new frontend scenarios. The two updated tests still give TRUE by induction;
they now require the new empty witness instead of forbidding one.

Format audit: [SV-Witnesses][format], commit ce2a3d81 (2026-12-03), including
the archived 2.0 correctness schema.

[format]: https://gitlab.com/sosy-lab/benchmarking/sv-witnesses

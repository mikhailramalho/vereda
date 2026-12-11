# Mixed C and Rust benchmark setup

Issue #1215 comes from Actions [run 48317640350][run].
The benchmark job installs clang but omits `llvm-23`, which supplies
`llvm-link`.
The regression job has the full build toolchain. Single-file Rust inputs do
not invoke the linker, explaining why they still give verdicts.

The original job discarded both failing outputs, so its exact error cannot be
recovered. With real LLVM 23 compilers and `llvm-link` absent, the benchmark
harness reproduces ERROR 6 for both sides on the existing minimal C+Rust test.
Both tails identify the missing linker. Making only that tool available gives
SUCCESSFUL on both sides, with no error output.

The benchmark setup now installs `llvm-23`. No-verdict runs print labelled base
and head output tails, limited to 12 lines and 4,096 characters. A matching
ERROR on both sides still fails a CORE comparison. Successful output remains
quiet, and timeout/OOM classification is unchanged.

All 25 configuration tests pass, covering both error tails, line and character
limits, successful silence and stopped-run classification. Frontend and output
reader checks pass too. The workflow parses as YAML, and all 15 shell bodies
pass `bash -n` after replacing Actions expressions with placeholders.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/48317640350

# Retiring loop checkpoints inside recursive calls (#900)

Incremental BMC saves an encoder checkpoint before a loop so that the next
bound resumes from it. When a loop's exiting header reaches no in-loop
continuation, `Walk::region` retires the checkpoint so that a later loop can
save a closer one. `Encoder::canDiscardCheckpoint` refused while a recursive
call's binding mark was active, because those marks held positions in the
checkpoint's two journals (the prefix `undoLog` and the `suffixLog`), and
clearing them lost caller values. So a loop inside a recursive call kept its
checkpoint, and the next loop replayed the older prefix.

The encoder now keeps the marks' positions itself, and a call state holds
only its depth. Retiring a checkpoint truncates `undoLog` at `prefixCursor`
(entries above it belong to frames that already returned and were replayed),
appends `suffixLog`, and shifts the suffix marks by the prefix length. Every
active caller then undoes the same entries in the same order as before:
first the suffix, then its part of the prefix. Saving a checkpoint records
the positions, and restoring it puts them back. No verdict, bound or check
changes.

`tests/encoder_checkpoint_retirement.cpp` covers marks in both journals, a
prefix frame that returned before retirement, and resuming after both prefix
frames returned; it fails on main and passes now, with and without
assertions. `incremental_retire_recursive_safe` and `_false` keep caller
values across recursion and two sequential loops, at `-m32` and `-m64`, with
and without `--incremental-solver`, and expect the retirement to happen.

On a recursive fixture with 81 frames and 800-iteration loops, peak memory
drops by 1.4 to 1.9 MB with the same time; on one whose deepest frame runs
two 2,000-iteration loops, the walk goes from 0.040 to 0.025 s. The existing
recursive-prefix and sequential-loop tests keep their verdicts and times.
The own suite passes (2,464), as do the imported incremental and recursion
tests (30 passed, 19 skipped).
